/* The movies (Film\*.avi in Artematica.dat: MS Video 1, 640x480 or 320x240, 22 kHz PCM). Artematica.exe
   (FUN_0040ca10) copies one to tmp.avi in the game folder and plays it with MCI in its own window
   (FUN_0041eb70 ...):
     open tmp.avi alias film wait          (the answer is the device id, which the game keeps)
     window film handle <game window> / put film destination at 0 0 640 480 / set film time format ms
     realize film normal wait / play film from 0 notify
   then waits for MM_MCINOTIFY (MCI_NOTIFY_SUCCESSFUL, device id) to its window, or Esc (its window procedure sends
   "stop film wait"), and closes it ("close film wait"). MCI's AVI window does not mix with our Direct3D picture,
   so these commands are ours: the movie is decoded with Video for Windows (AVIFile, msvidc32), shown scaled by
   present.c in the game window, its sound played with waveOut, which is also the clock. Esc, space, Enter or a
   click skip the movie; the game gets its MM_MCINOTIFY at the end either way. */
#include "dd.h"
#include <vfw.h>
#include <stdlib.h>
#include <shlwapi.h>

#define DEVICE_ID 1

static MCIERROR (WINAPI *real_mciSendStringA)(LPCSTR, LPSTR, UINT, HWND);
static char g_file[MAX_PATH];
static HWND g_window;           /* "window film handle" */
static BOOL g_open;

/* ---- playing ---- */

static volatile BOOL g_skip;

/* The game's messages while the movie plays: keys and clicks are ours (they skip the movie and must not reach the
   game, which would take Esc as a key of its own); the rest goes to the game's window procedure as usual. */
static void pump(void)
{
    MSG m;
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
        if (m.message == WM_KEYDOWN && (m.wParam == VK_ESCAPE || m.wParam == VK_SPACE || m.wParam == VK_RETURN)) g_skip = TRUE;
        if (m.message == WM_LBUTTONDOWN || m.message == WM_RBUTTONDOWN) g_skip = TRUE;
        if ((m.message >= WM_KEYFIRST && m.message <= WM_KEYLAST && m.message != WM_SYSKEYDOWN && m.message != WM_SYSKEYUP &&
             m.message != WM_SYSCHAR) ||
            (m.message >= WM_LBUTTONDOWN && m.message <= WM_MOUSELAST))
            continue;
        if (m.message == WM_QUIT) {
            PostQuitMessage((int)m.wParam);
            g_skip = TRUE;
            return;
        }
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
    if (test_input() && (input_test_key(0x01) || input_test_key(0x39) || input_test_key(0x1C))) g_skip = TRUE; /* Esc, space, Enter */
}

typedef struct {
    HWAVEOUT out;
    WAVEHDR hdr;
    BYTE *data;
    DWORD bytes_per_sec;
} Sound;

static BOOL sound_start(PAVISTREAM as, Sound *snd)
{
    LONG fmt_size = 0;
    if (test_muted()) return FALSE;
    if (AVIStreamReadFormat(as, 0, NULL, &fmt_size) || fmt_size < (LONG)sizeof(PCMWAVEFORMAT)) return FALSE;
    WAVEFORMATEX *wf = calloc(1, max(fmt_size, (LONG)sizeof(WAVEFORMATEX)));
    LONG bytes = 0, samples = 0;
    LONG start = AVIStreamStart(as), len = AVIStreamLength(as);
    BOOL ok = wf && !AVIStreamReadFormat(as, 0, wf, &fmt_size) && !AVIStreamRead(as, start, len, NULL, 0, &bytes, &samples) &&
              bytes > 0 && (snd->data = malloc(bytes)) != NULL &&
              !AVIStreamRead(as, start, len, snd->data, bytes, &bytes, &samples) &&
              waveOutOpen(&snd->out, WAVE_MAPPER, wf, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR;
    if (ok) {
        snd->bytes_per_sec = wf->nAvgBytesPerSec;
        snd->hdr.lpData = (LPSTR)snd->data;
        snd->hdr.dwBufferLength = bytes;
        waveOutPrepareHeader(snd->out, &snd->hdr, sizeof snd->hdr);
        waveOutWrite(snd->out, &snd->hdr, sizeof snd->hdr);
        log_debug("movie sound: %u Hz, %u channels, %u bits, %ld bytes", wf->nSamplesPerSec, wf->nChannels,
                  wf->wBitsPerSample, bytes);
    } else {
        log_line("movie sound cannot be played");
    }
    free(wf);
    return ok;
}

/* milliseconds played (the sound is the clock) */
static LONG sound_ms(Sound *snd)
{
    MMTIME t = { TIME_BYTES };
    if (waveOutGetPosition(snd->out, &t, sizeof t) || t.wType != TIME_BYTES || !snd->bytes_per_sec) return -1;
    return (LONG)((ULONGLONG)t.u.cb * 1000 / snd->bytes_per_sec);
}

static void sound_stop(Sound *snd)
{
    if (snd->out) {
        waveOutReset(snd->out);
        waveOutUnprepareHeader(snd->out, &snd->hdr, sizeof snd->hdr);
        waveOutClose(snd->out);
    }
    free(snd->data);
    memset(snd, 0, sizeof *snd);
}

/* Converts a decoded DIB (bottom-up or top-down; 8 bits with its colour table, 24 or 32 bits) into top-down BGRA. */
static BOOL to_bgra(const BITMAPINFOHEADER *bi, DWORD *out, int w, int h)
{
    int bits = bi->biBitCount;
    if ((bits != 8 && bits != 24 && bits != 32) || bi->biCompression != BI_RGB || bi->biWidth != w || abs(bi->biHeight) != h)
        return FALSE;
    const RGBQUAD *colors = (const RGBQUAD *)((const BYTE *)bi + bi->biSize);
    DWORD ncolors = bits == 8 ? (bi->biClrUsed ? bi->biClrUsed : 256) : bi->biClrUsed;
    const BYTE *pixels = (const BYTE *)colors + ncolors * 4;
    int bpp = bits / 8, stride = (w * bpp + 3) & ~3;
    for (int y = 0; y < h; y++) {
        const BYTE *src = pixels + (size_t)(bi->biHeight > 0 ? h - 1 - y : y) * stride;
        DWORD *dst = out + (size_t)y * w;
        if (bits == 8) {
            for (int x = 0; x < w; x++) {
                RGBQUAD c = src[x] < ncolors ? colors[src[x]] : (RGBQUAD){ 0 };
                dst[x] = 0xFF000000 | c.rgbRed << 16 | c.rgbGreen << 8 | c.rgbBlue;
            }
        } else {
            for (int x = 0; x < w; x++, src += bpp) dst[x] = 0xFF000000 | src[2] << 16 | src[1] << 8 | src[0];
        }
    }
    return TRUE;
}

/* Plays g_file; FALSE if it cannot be decoded. */
static BOOL play(void)
{
    PAVISTREAM vs = NULL, as = NULL;
    PGETFRAME gf = NULL;
    DWORD *frame = NULL;
    HWND hwnd = g_window;
    Sound snd = { 0 };
    BOOL ok = FALSE;
    AVIFileInit();
    if (AVIStreamOpenFromFileA(&vs, g_file, streamtypeVIDEO, 0, OF_READ | OF_SHARE_DENY_NONE, NULL)) {
        log_line("movie %s: no video stream", g_file);
        goto done;
    }
    AVISTREAMINFOA info;
    AVIStreamInfoA(vs, &info, sizeof info);
    int w = info.rcFrame.right - info.rcFrame.left, h = info.rcFrame.bottom - info.rcFrame.top;
    BITMAPINFOHEADER want = { sizeof want, w, h, 1, 32, BI_RGB };
    gf = AVIStreamGetFrameOpen(vs, &want);
    if (!gf) {
        want.biBitCount = 24;
        gf = AVIStreamGetFrameOpen(vs, &want);
    }
    if (!gf) /* Credits.avi is 8-bit MS Video 1, which decodes only to 8 bits: its own format then */
        gf = AVIStreamGetFrameOpen(vs, NULL);
    if (!gf || w <= 0 || h <= 0 || !(frame = malloc((size_t)w * h * 4))) {
        log_line("movie %s: no decoder for '%.4s' %dx%d", g_file, (char *)&info.fccHandler, w, h);
        goto done;
    }
    LONG first = AVIStreamStart(vs), count = AVIStreamLength(vs);
    LONG total_ms = AVIStreamSampleToTime(vs, first + count);
    log_line("movie %s: '%.4s' %dx%d, %ld frames, %ld ms", g_file, (char *)&info.fccHandler, w, h, count, total_ms);
    ok = TRUE;

    if (!AVIStreamOpenFromFileA(&as, g_file, streamtypeAUDIO, 0, OF_READ | OF_SHARE_DENY_NONE, NULL)) sound_start(as, &snd);
    LARGE_INTEGER freq, t0, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    LONG shown = -1;
    g_skip = FALSE;
    while (!g_skip) {
        pump();
        QueryPerformanceCounter(&now);
        LONG wall = (LONG)((now.QuadPart - t0.QuadPart) * 1000 / freq.QuadPart);
        LONG ms = snd.out ? sound_ms(&snd) : -1;
        if (ms < 0) ms = wall;
        if (ms >= total_ms || wall > total_ms + 3000) break;
        LONG n = AVIStreamTimeToSample(vs, ms);
        if (n < first) n = first;
        if (n != shown && n < first + count) {
            const BITMAPINFOHEADER *bi = AVIStreamGetFrame(gf, n);
            if (bi && to_bgra(bi, frame, w, h) && hwnd) present_movie_frame(hwnd, frame, w, h);
            shown = n;
        }
        Sleep(2);
    }
    if (g_skip) log_line("movie skipped");
    present_movie_end();
done:
    sound_stop(&snd);
    free(frame);
    if (gf) AVIStreamGetFrameClose(gf);
    if (as) AVIStreamRelease(as);
    if (vs) AVIStreamRelease(vs);
    AVIFileExit();
    return ok;
}

/* ---- the MCI commands ---- */

static BOOL starts_with(const char *s, const char *prefix) { return !_strnicmp(s, prefix, lstrlenA(prefix)); }

static void answer(LPSTR ret, UINT size, const char *text)
{
    if (ret && size) lstrcpynA(ret, text, size);
}

static MCIERROR WINAPI my_mciSendStringA(LPCSTR cmd, LPSTR ret, UINT ret_size, HWND cb)
{
    if (!cmd || !StrStrIA(cmd, " film")) return real_mciSendStringA(cmd, ret, ret_size, cb);
    log_debug("MCI: %s", cmd);
    answer(ret, ret_size, "");
    if (starts_with(cmd, "open ")) {
        const char *name = cmd + 5, *end = StrStrIA(name, " alias film");
        if (!end || end - name >= MAX_PATH) return MCIERR_UNRECOGNIZED_COMMAND;
        lstrcpynA(g_file, name, (int)(end - name) + 1);
        if (GetFileAttributesA(g_file) == INVALID_FILE_ATTRIBUTES) return MCIERR_FILE_NOT_FOUND;
        g_open = TRUE;
        answer(ret, ret_size, "1");
        return 0;
    }
    if (!g_open) return MCIERR_INVALID_DEVICE_NAME;
    if (starts_with(cmd, "window film handle ")) {
        g_window = (HWND)(ULONG_PTR)strtoul(cmd + 19, NULL, 10);
        return 0;
    }
    if (starts_with(cmd, "play film")) {
        g_skip = FALSE;
        if (!play()) log_line("movie %s cannot be played: skipped", g_file);
        /* the game waits for the end of a "notify" play; the movie is over already */
        if (StrStrIA(cmd, " notify") && cb) PostMessageA(cb, MM_MCINOTIFY, MCI_NOTIFY_SUCCESSFUL, DEVICE_ID);
        return 0;
    }
    if (starts_with(cmd, "stop film")) {
        g_skip = TRUE;
        return 0;
    }
    if (starts_with(cmd, "close film")) {
        g_open = FALSE;
        return 0;
    }
    return 0; /* put destination, set time format, realize */
}

void video_install_hooks(HMODULE mod, const char *ini)
{
    hook_iat(mod, "winmm.dll", "mciSendStringA", my_mciSendStringA, (void **)&real_mciSendStringA);
    if (!real_mciSendStringA) real_mciSendStringA = (void *)GetProcAddress(LoadLibraryA("winmm.dll"), "mciSendStringA");
}

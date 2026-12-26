// ESPCOMP.H - "ESP-Companion processing" for MUSIC.CPP (2026-12-25).
// The PC sends the MP3 file over the parallel link, the ESP32 decodes it and sends the sound back
// (4-bit ADPCM, or 16-bit where the link is fast enough), and MUSIC plays it on the Sound Blaster. Needs ESPTSR + ESPLPT and Companion firmware with MP3 (LINKPROTO.md, A0-A3).
// Without them MUSIC decodes by itself, as before.
//
// Not with the PC speaker: MUSIC then keeps the timer to itself (speaker_handler), the BIOS clock
// stands still, and ESPLPT would wait for ever if the link broke.
//
// Every request may be repeated safely, so a lost answer costs nothing but time.

int comp_on = 0;        // the option in the File menu (config.txt: esp_companion)
int comp_active = 0;    // this song is decoded by the companion
int comp_buffering = 0; // waiting for sound
int comp_busy = 0;      // more to send or fetch: do not wait for the screen
char comp_msg[80] = "";
clock_t comp_msg_until = 0;

extern int file_is_native_wav;

// 4-bit ADPCM (IMA). p: per channel last value(2) index(1), then the samples: stereo L = low half, R = high half.
static const short adpcm_steps[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,
  130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,
  2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,
  18500,20350,22385,24623,27086,29794,32767};
// Tables: change and next index for every index and code, so a sample costs two lookups and a clamp
static int adpcm_change[89][16];
static unsigned char adpcm_next[89][16];
static int adpcm_ready = 0;

static void adpcm_tables() {
    static const signed char move[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    for (int i = 0; i < 89; i++) for (int n = 0; n < 16; n++) {
        int s = adpcm_steps[i], d = s >> 3, k = i + move[n & 7];
        if (n & 4) d += s;
        if (n & 2) d += s >> 1;
        if (n & 1) d += s >> 2;
        adpcm_change[i][n] = (n & 8) ? -d : d;
        adpcm_next[i][n] = k < 0 ? 0 : (k > 88 ? 88 : k);
    }
    adpcm_ready = 1;
}

static void adpcm_unpack(const unsigned char* p, short* out, int frames, int channels) {
    int pred[2], idx[2], c, i;
    if (!adpcm_ready) adpcm_tables();
    for (c = 0; c < channels; c++, p += 3) { pred[c] = (short)(p[0] | (p[1] << 8)); idx[c] = p[2] > 88 ? 88 : p[2]; }
    int a = pred[0], ia = idx[0], b, ib, bytes = channels == 2 ? frames : frames / 2;
    if (channels == 2) { b = pred[1]; ib = idx[1]; }
    for (i = 0; i < bytes; i++) {
        int n = *p & 15, m = *p++ >> 4;
        a += adpcm_change[ia][n]; ia = adpcm_next[ia][n];
        if ((short)a != a) a = a < 0 ? -32768 : 32767;
        *out++ = (short)a;
        if (channels == 2) { 
            b += adpcm_change[ib][m]; ib = adpcm_next[ib][m];
            if ((short)b != b) b = b < 0 ? -32768 : 32767;
            *out++ = (short)b;
        } else {
            a += adpcm_change[ia][m]; ia = adpcm_next[ia][m];
            if ((short)a != a) a = a < 0 ? -32768 : 32767;
            *out++ = (short)a;
        }
    }
}

#define COMP_RING   262144   // samples: 6 s of 22 kHz stereo (power of two)
#define COMP_CHUNK  1024     // bytes of MP3 in one request: short enough to keep the screen alive
#define COMP_REPLY  4000
static short *comp_ring = NULL;
static unsigned comp_head, comp_tail;
static unsigned char comp_file[16384], comp_reply[4200];
static short comp_pcm[8192];
static long comp_file_at, comp_file_len;           // what comp_file holds (stream positions)
static long comp_base, comp_total, comp_sent, comp_room;   // stream start in the file, length, sent, free on the ESP32
static int comp_rate, comp_ch, comp_ended, comp_err, comp_tries, comp_rlen;
static int comp_slack = 100;                       // % of the link speed to count on; less after a gap
static unsigned char comp_gen = 0, comp_seq = 0;
static clock_t comp_next_read, comp_next_try, comp_last;
static double comp_up_bytes, comp_down_bytes;
static long comp_up_time, comp_down_time;
static int comp_dos_seg = 0, comp_dos_sel = 0;

static void comp_say(const char* text) {
    strncpy(comp_msg, text, 73); comp_msg[73] = '\0';
    comp_msg_until = clock() + CLOCKS_PER_SEC * 6;
}
static void comp_put32(unsigned char* p, unsigned long v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static unsigned long comp_get32(const unsigned char* p) { return p[0] | (p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24); }

#ifdef COMP_SIM
#include "COMPSIM.H"   // test build: the ESP32's decoder inside MUSIC
#else
// 0 = ready, 1 = no ESPTSR, 2 = no parallel link
static int comp_present() {
    __dpmi_regs r; memset(&r, 0, sizeof r);
    r.x.ax = 0xD7B0; r.x.bx = 0x4553;
    __dpmi_int(0x2F, &r);
    if (r.x.ax != 0x5345) return 1;
    memset(&r, 0, sizeof r);
    r.x.ax = 0xD7B0; r.x.bx = 0x4553; r.x.cx = 15;
    __dpmi_int(0x2F, &r);
    if (r.x.ax != 0x4C50) return 2;
    return _farpeekb(_dos_ds, r.x.es * 16 + r.x.bx + 28) ? 0 : 2;   // ESPLPT's Stats.up
}

// One request: status, or 0xFFFF without an answer. The answer is in comp_reply, comp_rlen bytes.
static int comp_call(int cmd, const unsigned char* head, int hlen, const unsigned char* data, int dlen, int max) {
    __dpmi_regs r; unsigned char q[24];
    if (!comp_dos_seg) {   // 0: request, 32: data, 2112: answer
        comp_dos_seg = __dpmi_allocate_dos_memory((2112 + 4200 + 15) >> 4, &comp_dos_sel);
        if (comp_dos_seg <= 0) { comp_dos_seg = 0; return 0xFFFF; }
    }
    unsigned long at = comp_dos_seg * 16UL;
    memset(&r, 0, sizeof r); memset(q, 0, sizeof q);
    q[0] = cmd; q[1] = hlen; memcpy(q + 2, head, hlen);
    r.x.cx = 1;
    if (dlen > 0) {
        q[10] = dlen; q[11] = dlen >> 8; q[12] = 32; q[13] = 0; q[14] = comp_dos_seg; q[15] = comp_dos_seg >> 8;
        dosmemput(data, dlen, at + 32);
        r.x.cx = 11;
    }
    dosmemput(q, sizeof q, at);
    r.x.ax = 0xD7B0; r.x.bx = 0x4553;
    r.x.ds = comp_dos_seg; r.x.si = 0;
    r.x.es = comp_dos_seg; r.x.di = 2112; r.x.dx = max;
    if (__dpmi_int(0x2F, &r) != 0) return 0xFFFF;
    comp_rlen = 0;
    if (r.x.ax > 0xFF) return 0xFFFF;
    if (r.x.cx > max) return 0xFFFF;
    comp_rlen = r.x.cx;
    if (comp_rlen) dosmemget(at + 2112, comp_rlen, comp_reply);
    return r.x.ax;
}
#endif

static int comp_ask(int cmd, const unsigned char* head, int hlen, const unsigned char* data, int dlen, int max) {
    int st = 0xFFFF;
    for (int i = 0; i < 3 && st == 0xFFFF; i++) st = comp_call(cmd, head, hlen, data, dlen, max);
    comp_last = clock();
    return st;
}

// A new stream from this place in the MP3; the ESP32 forgets the old one. keep: play on what is here already.
static int comp_open(long from, int keep) {
    unsigned char h[11];
    comp_gen++;
    h[0] = 1; h[1] = comp_gen; h[2] = comp_ch; comp_put32(h + 3, comp_rate); comp_put32(h + 7, file_size - start_off - from);
    int st = comp_ask(0xA0, h, 11, NULL, 0, 16);
    if (st == 0 && (comp_rlen < 5 || comp_reply[0] != 1)) st = 3;
    if (st) return st;
    comp_base = start_off + from; comp_total = file_size - start_off - from; comp_sent = 0;
    comp_room = comp_get32(comp_reply + 1);
    comp_file_at = comp_file_len = 0; comp_ended = 0; comp_err = 0; comp_next_read = 0;
    comp_up_bytes = comp_down_bytes = 0; comp_up_time = comp_down_time = 0;
    if (!keep) { comp_head = comp_tail = 0; comp_buffering = 1; }
    comp_busy = 1;
    return 0;
}

// The output format by the same rules as at the start of the program
static void comp_pick_output(int most, int* rate, int* channels) {
    int r = current_sample_rate, c = custom_channels > 0 ? custom_channels : current_channels;
    {
        if (r > most) r = most;
        if (custom_sample_rate > 0) r = custom_sample_rate;
        if (r > 44100) r = 44100;
        if (!is_sb16) {
            if (dsp_major < 3) { c = 1; if (r > (has_auto_init ? 44100 : 21739)) r = has_auto_init ? 44100 : 21739; }
            else if (c == 2 && r > 22050) r = 22050;
            int out = r * c, tc = 256 - ((1000000 + out / 2) / out);
            r = 1000000 / (256 - tc) / c;
        }
    }
    *rate = r; *channels = c;
}

// Called for every MP3 when it is opened. On success the companion decodes it.
int comp_begin_song() {
    comp_active = 0;
    if (!comp_on || file_is_native_wav || file_size - start_off < 1024) return 0;
    if (global_is_pc_speaker) { comp_say("ESP-Companion processing needs the Sound Blaster: decoding here"); return 0; }
    int here = comp_present();
    if (here) { comp_say(here == 1 ? "ESP-Companion not found (load ESPTSR and ESPLPT): decoding here" 
                                   : "ESP-Companion: no parallel link (ESPLPT): decoding here"); return 0; }
    if (!comp_ring) comp_ring = (short*)malloc(COMP_RING * sizeof(short));
    if (!comp_ring) { comp_say("Not enough memory for ESP-Companion processing"); return 0; }
    comp_pick_output(22050, &comp_rate, &comp_ch);
    comp_slack = 100; comp_tries = 0;
    int st = comp_open(0, 0);
    if (st) { comp_say(st == 3 ? "ESP-Companion: its firmware has no MP3 decoder yet: decoding here" 
                     : st == 0xFFFF ? "ESP-Companion does not answer: decoding here"
                                    : "ESP-Companion has no memory free: decoding here"); return 0; }
    comp_active = 1;
    target_sample_rate = comp_rate; target_channels = comp_ch;
    resample_step = ((unsigned long long)current_sample_rate << 16) / target_sample_rate; resample_pos = 0;
    return 1;
}

void comp_stop() {
    if (comp_active) { comp_active = 0; comp_buffering = comp_busy = 0; if (!comp_err) comp_call(0xA3, comp_reply, 0, NULL, 0, 16); }
}

static int comp_waiting() { return comp_head - comp_tail; }
static double comp_up_speed()   { return comp_up_time   > 0 ? comp_up_bytes   * CLOCKS_PER_SEC / comp_up_time   : 1e6; }
static double comp_down_speed() { return comp_down_time > 0 ? comp_down_bytes * CLOCKS_PER_SEC / comp_down_time : 1e6; }
static double comp_mp3_speed()  { return ui_total_seconds > 0 ? (double)(file_size - start_off) / ui_total_seconds : 16000.0; }

static int comp_fail() {
#ifdef COMP_SIM
    sim_note("fail", comp_sent, comp_rlen);
#endif
    comp_err = 1; comp_tries++;
    comp_next_try = clock() + CLOCKS_PER_SEC;
    return 0;
}

static int comp_send() {
    if (comp_sent < comp_file_at || comp_sent >= comp_file_at + comp_file_len) {
        fseek(active_audio_file, comp_base + comp_sent, SEEK_SET);
        int n = safe_disk_read(comp_file, 1, sizeof comp_file, active_audio_file);
        if (n <= 0) { n = sizeof comp_file; memset(comp_file, 0, n); }   // unreadable: silence, the song goes on
        comp_file_at = comp_sent; comp_file_len = n;
    }
    long n = comp_file_at + comp_file_len - comp_sent;
    if (n > COMP_CHUNK) n = COMP_CHUNK;
    if (n > comp_total - comp_sent) n = comp_total - comp_sent;
    if (n > comp_room) n = comp_room;
    unsigned char h[5]; comp_put32(h, comp_sent); h[4] = comp_gen;
    clock_t t = clock();
    int st = comp_ask(0xA1, h, 5, comp_file + (comp_sent - comp_file_at), n, 16);
    if (st || comp_rlen < 8) return comp_fail();
    comp_up_time += clock() - t; comp_up_bytes += n;
    long got = comp_get32(comp_reply);
    if (got < comp_sent || got > comp_sent + n) return comp_fail();
    comp_sent = got; comp_room = comp_get32(comp_reply + 4);
    return 1;
}

static int comp_fetch() {
    unsigned char h[5]; double pcm = comp_rate * comp_ch * 2.0;
    // 16-bit sound where it takes less than half of the time, else 4-bit
    int format = pcm / comp_down_speed() + (comp_sent < comp_total ? comp_mp3_speed() / comp_up_speed() : 0) < 0.5 ? 0 : 1;
    if (comp_down_bytes < 20000) format = 1;       // speed not known yet
    h[0] = comp_gen; h[1] = ++comp_seq; h[2] = COMP_REPLY & 255; h[3] = COMP_REPLY >> 8; h[4] = format;
    clock_t t = clock();
    if (comp_ask(0xA2, h, 5, NULL, 0, COMP_REPLY) || comp_rlen < 16) return comp_fail();
    t = clock() - t;
    int n = comp_reply[14] | (comp_reply[15] << 8);
    int bytes = comp_reply[1] ? n * comp_ch / 2 + 3 * comp_ch : n * comp_ch * 2;
    if (comp_rlen != 16 + bytes || n * comp_ch > (int)(sizeof comp_pcm / 2)) return comp_fail();
    if (n > 500) { comp_down_time += t; comp_down_bytes += comp_rlen; }
    if (comp_reply[1]) adpcm_unpack(comp_reply + 16, comp_pcm, n, comp_ch); else memcpy(comp_pcm, comp_reply + 16, bytes);
    for (int i = 0; i < n * comp_ch; i++) comp_ring[comp_head++ & (COMP_RING - 1)] = comp_pcm[i];
    comp_room = comp_get32(comp_reply + 6);
    if (n) { comp_tries = 0; frames_decoded++; }
    if (comp_reply[0] & 1) comp_ended = 1;
    if (comp_reply[0] & 2) comp_say("ESP-Companion found no MP3 sound in this file");
    if (n < 900) comp_next_read = clock() + CLOCKS_PER_SEC / 9;     // let it decode some more first
    return n > 0;
}

// Can the rest of the song keep up with playing?
static void comp_check_start() {
    if (!comp_buffering) return;
    long left = comp_total - comp_sent; int second = comp_rate * comp_ch;
    if (!comp_ended && comp_waiting() < second * 2) return;
    if (left > 0 && comp_room >= 4096) {
        if (comp_sent < 12288) return;                               // speed not known yet
        double share = 0.9 - second * 0.5 / comp_down_speed();       // the rest goes to the sound and the screen
        if (share < 0.3) share = 0.3;
        if (left > comp_total / comp_mp3_speed() * comp_up_speed() * share * comp_slack / 100) return;
    }
    comp_buffering = 0;
}

static int comp_percent() {   // of the wait
    double play = comp_total / comp_mp3_speed(), share = 0.9 - comp_rate * comp_ch * 0.5 / comp_down_speed();
    if (share < 0.3) share = 0.3;
    double need = comp_total - play * comp_up_speed() * share * comp_slack / 100;
    int a = need > 1 ? (int)(comp_sent * 100.0 / need) : 100, b = comp_waiting() * 50 / (comp_rate * comp_ch);
    if (b < a) a = b;
    return a > 99 ? 99 : a;
}

void seek_audio(float pct);
// One request, if there is something to do
static int comp_step() {
    clock_t now = clock();
    if (comp_err) {
        if (is_paused || now < comp_next_try) return 0;
        if (comp_tries > 5) {                                        // gone for good
            comp_tries = 0;
            if (comp_waiting() > 0 && !comp_buffering) { comp_tries = 6; return 0; }   // play the rest first
            if (global_is_486) { is_paused = 1; comp_buffering = 1; comp_say("ESP-Companion does not answer. Press Play to try again"); }
            else {
                comp_active = 0; comp_buffering = comp_busy = 0;
                comp_say("ESP-Companion does not answer: decoding here");
                seek_audio(ui_total_seconds > 0 ? (float)ui_total_samples_played / target_sample_rate / ui_total_seconds : 0.0f);
            }
            return 0;
        }
        // open it again where the sound we have ends
        double at = (double)(ui_total_samples_played + comp_waiting() / comp_ch) / comp_rate * comp_mp3_speed();
        if (at > file_size - start_off - 2) { comp_err = 0; comp_ended = 1; return 0; }
        int tries = comp_tries;
        if (comp_present() || comp_open((long)at, 1)) return comp_fail();
        comp_tries = tries;
        return 1;
    }
    int have = comp_waiting(), second = comp_rate * comp_ch;
    int can_send = comp_sent < comp_total && comp_room >= COMP_CHUNK;
    int can_read = !comp_ended && have <= COMP_RING - (int)(sizeof comp_pcm / 2) && now >= comp_next_read && comp_sent > 0;
    if (can_read && (!can_send || have < second * 2) && comp_fetch()) return 1;
    if (comp_err) return 0;
    if (can_send) return comp_send();
    if (comp_sent < comp_total && comp_room < COMP_CHUNK && comp_room > 0 && comp_total - comp_sent <= comp_room) return comp_send();
    if (now - comp_last > CLOCKS_PER_SEC * 30) {                     // paused for long: we are still here
        unsigned char h[5]; comp_put32(h, comp_sent); h[4] = comp_gen;
        if (comp_ask(0xA1, h, 5, NULL, 0, 16)) comp_fail();
    }
    return 0;
}

// From the main loop: send and fetch for a moment
void comp_pump() {
    if (!comp_active || !active_audio_file) return;
    clock_t until = clock() + CLOCKS_PER_SEC / (comp_buffering ? 8 : 16);
    do comp_busy = comp_step();
    while (comp_busy && comp_active && refill_request == 0 && clock() < until && !kbhit());
    if (comp_active) comp_check_start();
}

// Sound for the sound card: bytes put in dst, 0 = none (now, or for good: comp_finished)
int comp_take(unsigned char* dst, int bytes) {
    if (comp_buffering) return 0;
    int n = active_bitdepth == 8 ? bytes : bytes / 2;
    if (n > comp_waiting()) n = comp_waiting();
    n -= n % comp_ch;
    if (n <= 0) {
        if (!comp_ended) { comp_buffering = 1; buffer_skips++; if (comp_slack > 40) comp_slack -= 15; }
        return 0;
    }
    if (active_bitdepth == 8) for (int i = 0; i < n; i++) dst[i] = (comp_ring[comp_tail++ & (COMP_RING - 1)] >> 8) + 128;
    else for (int i = 0; i < n; i++) ((short*)dst)[i] = comp_ring[comp_tail++ & (COMP_RING - 1)];
    ui_total_samples_played += n / comp_ch;
#ifdef COMP_SIM
    sim_sound(dst, active_bitdepth == 8 ? n : n * 2);
#endif
    return active_bitdepth == 8 ? n : n * 2;
}
int comp_finished() { return comp_ended && comp_waiting() < comp_ch; }

void comp_seek(long from) {
    if (from > file_size - start_off - 1024) from = file_size - start_off - 1024;
    comp_tries = 0;
    if (comp_open(from, 0)) { comp_head = comp_tail = 0; comp_ended = 0; comp_buffering = 1; comp_fail(); }
}

// The line under the visualizer
void comp_status(char* s) {
    static int passes = 0;
    if (!global_is_pc_speaker) passes = 0;
    else if (clock() < comp_msg_until && ++passes > 300) { comp_msg_until = 0; passes = 0; }   // the clock stands still there
    if (clock() < comp_msg_until) { strcpy(s, comp_msg); return; }
    if (!comp_active) { s[0] = '\0'; return; }
    if (comp_err) sprintf(s, "ESP-Companion: connecting again...");
    else if (comp_buffering) sprintf(s, "ESP-Companion: loading %d%%", comp_percent());
    else if (comp_sent < comp_total) sprintf(s, "ESP-Companion processing (sent %d%%)", (int)(comp_sent * 100.0 / comp_total));
    else sprintf(s, "ESP-Companion processing");
}
void comp_details(char* s) {
    char u[16], d[16];
    if (comp_up_time > 0) sprintf(u, "%.1f", comp_up_speed() / 1024); else strcpy(u, "-");
    if (comp_down_time > 0) sprintf(d, "%.1f", comp_down_speed() / 1024); else strcpy(d, "-");
    sprintf(s, "Companion   : up %s KB/s, down %s KB/s, %.1f s ready", u, d, (double)comp_waiting() / (comp_rate * comp_ch));
}

#pragma once
#include <string.h>

// Shared by the launcher and both ARM9 entry points, including direct .gba boots.
// Keep scratch space on the boot stack bounded independently of comment length.
namespace WifiIni {
constexpr unsigned capacity = 8192;
struct Profile {
    char ssid[33] = {};
    char server[16] = {};
    u32 ip = 0, room = 1234, port = 37373;
    bool link = true, online = false;
};

static bool space(char c) { return c == ' ' || c == '\t'; }
static bool ipv4(const char *p, u32& out)
{
    out = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
        unsigned v = 0;
        const char *start = p;
        while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
        if (start == p || p-start > 3 || v > 255) return false;
        out |= v << shift;
        if (shift != 24 && *p++ != '.') return false;
    }
    return !*p && out && out != 0xffffffffu;
}

// Avoid pulling the large newlib strcmp/strcpy into the cartridge kernel.
[[gnu::noinline]] static bool key(const char *s, const char *name)
{
    while (*s && *s == *name) { ++s; ++name; }
    return *s == *name;
}

static bool parse(char *s, Profile& cfg, bool over)
{
    while (space(*s)) ++s;
    if (!*s || *s == '#' || *s == ';') return true;
    char *v = strchr(s, '=');
    if (!v) return !over;
    char *end = v++;
    while (end > s && space(end[-1])) --end;
    *end = 0;
    while (space(*v)) ++v;
    end = v + strlen(v);
    while (end > v && space(end[-1])) --end;
    *end = 0;
    if (key(s, "ssid")) {
        if (over || end-v > 32) return false;
        memcpy(cfg.ssid, v, end-v+1);
    } else if (key(s, "server")) {
        if (over || !ipv4(v, cfg.ip)) return false;
        memcpy(cfg.server, v, end-v+1);
    } else {
        const bool port = key(s, "port"), room = key(s, "room");
        const bool link = key(s, "link");
        if (!port && !room && !link && !key(s, "online")) return true;
        if (over || !*v) return false;
        u32 n = 0, max = room ? 999999 : port ? 65535 : 1;
        while (*v) {
            if (*v < '0' || *v > '9') return false;
            n = n * 10 + (*v++ - '0');
            if (n > max) return false;
        }
        if (port) cfg.port = n;
        else if (room) cfg.room = n;
        else if (link) cfg.link = n;
        else cfg.online = n;
    }
    return true;
}

[[gnu::noinline, gnu::optimize("Os")]] static bool read(FIL& file, Profile& cfg)
{
    if (f_size(&file) >= capacity) return false;
    unsigned left = f_size(&file), used = 0;
    bool over = false;
    char chunk[96], line[96];
    while (left) {
        UINT got, want = left < sizeof(chunk) ? left : sizeof(chunk);
        if (f_read(&file, chunk, want, &got) != FR_OK || got != want) return false;
        unsigned i = (left == f_size(&file) && got >= 3 && !memcmp(chunk, "\xef\xbb\xbf", 3)) ? 3 : 0;
        left -= got;
        for (; i < got; ++i) {
            char c = chunk[i];
            if (!c) return false;
            if (c == '\r' || c == '\n') {
                line[used] = 0;
                if (!parse(line, cfg, over)) return false;
                used = 0;
                over = false;
            } else if (used < sizeof(line)-1) line[used++] = c;
            else over = true;
        }
    }
    line[used] = 0;
    return parse(line, cfg, over) && cfg.room && cfg.port;
}
}

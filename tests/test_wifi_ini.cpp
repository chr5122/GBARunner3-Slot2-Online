// Host regression test. Compile with a C++17 compiler, no DS SDK required.
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
using u32 = uint32_t;
using UINT = unsigned;
struct FIL {
    std::string bytes;
    size_t pos = 0;
    bool shortRead = false;
};
constexpr int FR_OK = 0;
static size_t f_size(FIL* f) { return f->bytes.size(); }
static int f_read(FIL* f, void* buf, UINT n, UINT* got)
{
    assert(n <= 96 && f->pos+n <= f_size(f));
    *got = n - (f->shortRead && f->pos > 0);
    memcpy(buf, f->bytes.data()+f->pos, *got);
    f->pos += *got;
    return FR_OK;
}
#include "../patch/code/core/common/WifiIni.h"

int main()
{
    const std::string base = "ssid = my #AP=1\r\nserver\t= 192.0.2.10\rport = 39512\nonline = 1\n";
    for (unsigned i = 0; i < 192; ++i) {
        FIL f{"\xef\xbb\xbf" + base + " ; " + std::string(256+i,'a') +
              "中文注释\nroom=1\r\n room = 5432 \nretry=3\nprofile=2"};
        WifiIni::Profile w;
        assert(WifiIni::read(f,w));
        assert(w.link && w.online && w.ip==0x0a0200c0 && w.room==5432 && w.port==39512);
        assert(!strcmp(w.ssid,"my #AP=1") && !strcmp(w.server,"192.0.2.10"));
    }
    FIL f{base + "link=0\nssid=" + std::string(32,'s') + "\n#"};
    f.bytes.resize(WifiIni::capacity-1,'a');
    WifiIni::Profile w;
    assert(WifiIni::read(f,w) && !w.link && w.online && strlen(w.ssid)==32);
    f.pos = 0;
    f.shortRead = true;
    assert(!WifiIni::read(f,w));
    f = FIL{f.bytes+"x"};
    assert(!WifiIni::read(f,w));
    for (auto bad : {"room=0","room=1000000","room=-3","room=3bad","port=0",
                     "port=65536","server=192.0.2.256","server=1.2.3","online=2",
                     "link=","ssid=012345678901234567890123456789012"}) {
        FIL broken{base+bad};
        WifiIni::Profile invalid;
        assert(!WifiIni::read(broken,invalid));
    }
    FIL nul{base+'\0'+"room=111"};
    assert(!WifiIni::read(nul,w));
    std::cout << "Wi-Fi profiles passed (192 boundary cases, legacy flags, file limits and invalid fields)\n";
}

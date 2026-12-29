#pragma once
// The launcher owns a temporary mailbox in main RAM, never the game mailbox.
// ARM7 alone writes this report. ARM9 invalidates it, never flushes it in use.
#define BOOT_WIFI_MAGIC 0x31574642u
#define BOOT_WIFI_LIMIT 16
typedef struct {
    u8 length, channel;
    char name[32];
} BootWifiAp;
typedef struct BootWifiReport {
    volatile u32 released, count, channel, rttUs, ticks;
    BootWifiAp aps[BOOT_WIFI_LIMIT];
} BootWifiReport;
#ifdef __cplusplus
struct alignas(32) BootWifiSession {
    Mailbox radio;
    BootWifiReport report;
};
static_assert(offsetof(BootWifiSession,report)==sizeof(Mailbox));
#endif

static inline void bootRememberAp(BootWifiReport* r, const u8* name, unsigned len, u8 channel)
{
    const unsigned n = r->count;
    if (!len || len>32 || channel<1 || channel>13 || n>=BOOT_WIFI_LIMIT || name[0]==' ' || name[len-1]==' ') return;
    for (unsigned i=0;i<len;++i)
        if (name[i]<32 || name[i]==127) return;
    for (unsigned i=0;i<n;++i)
        if (r->aps[i].length==len && !memcmp(r->aps[i].name,name,len)) return;
    BootWifiAp* entry=&r->aps[n];
    memcpy(entry->name,name,len);
    entry->length=len;
    entry->channel=channel;
    asm volatile("" ::: "memory");
    r->count=n+1;
}

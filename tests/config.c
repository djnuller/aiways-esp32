#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "config.h"

int main(void) {
    hotspot_config_t cfg;
    unsigned char page[CONFIG_LIMIT + 1];
    memset(page, 0xff, sizeof(page));
    assert(!parse_config(page,sizeof(page),&cfg));
    const char *txt = "\xef\xbb\xbf# Hotspot\r\nssid=Mit Ø-net\r\npassword=Abc=#123456\r\napn=data.net\r\nclients=2\r\nchannel=11";
    memcpy(page,txt,strlen(txt));
    assert(parse_config(page,sizeof(page),&cfg));
    assert(!strcmp(cfg.password,"Abc=#123456") && !strcmp(cfg.ssid,"Mit Ø-net"));
    assert(cfg.clients==2 && cfg.channel==11 && !strcmp(cfg.apn,"data.net"));
    const char *ok = "ssid=WiFi\npassword=12345678\n";
    assert(parse_config((const unsigned char *)ok,strlen(ok),&cfg) && cfg.channel==6 && cfg.clients==4);
    const char *bad[] = {"password=12345678", "ssid=x\npassword=", "ssid=x\npassword=12345678\nssid=b",
        "ssid=x\npassword=short", "ssid=a\npassword=12345678\napn=\"x", "ssid=x\npassword=12345678\nchannel=0",
        "ssid=x\npassword=12345678\nclients=5","ssid=x\npassword=12345678\nunknown=0"};
    for (size_t i=0; i<sizeof(bad)/sizeof(*bad); ++i)
        assert(!parse_config((const unsigned char *)bad[i],strlen(bad[i]),&cfg));
    memset(page,'x',sizeof(page));
    assert(!parse_config(page,sizeof(page),&cfg));
    puts("Firmware config parser OK");
}

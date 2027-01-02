#pragma once
#include "modem_at_parser.h"

// The modem task owns each search, including retries and persistence.
const char *choose_apn(at_handle_t modem, const char *context, bool retry);
bool search_enabled(void);
bool check_internet(void);
bool remember_apn(void);
bool more_apns(void);
void restore_profile(at_handle_t modem);

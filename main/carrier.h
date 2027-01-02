#pragma once
#include "modem_at_parser.h"

// Returns a static APN, or NULL to keep the current modem profile.
const char *detect_apn(at_handle_t modem, bool *danish_network);

#pragma once

namespace gex {
constexpr int password_length = 8;
void encode_password(char *out, int level_index, const unsigned char *collection, const unsigned char *discovery,
                     int bonus_mask);
}

extern "C" int PasswordIsValid(const char *password);

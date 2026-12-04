# Script mode: writes OUT, a C++ file that defines SYMBOL as the bytes of IN.
file(READ "${IN}" hex HEX)
string(LENGTH "${hex}" length)
math(EXPR size "${length} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
string(REGEX REPLACE "(0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,)" "\\1\n" bytes "${bytes}")
file(WRITE "${OUT}" "// Generated from ${IN}. Do not edit.\n#include <string_view>\nnamespace\n{\n\tconst unsigned char kData[] = {\n${bytes}0 };\n}\nextern const std::string_view ${SYMBOL}{ reinterpret_cast<const char*>(kData), ${size} };\n")

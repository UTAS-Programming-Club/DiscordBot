#!/usr/bin/env sh
set -eu

curl --etag-compare etag.txt --etag-save etag.txt --remote-name https://curl.se/ca/cacert.pem
clang-23 -std=gnu23 -Wall -Wextra -DMG_TLS=MG_TLS_OPENSSL -I third_party/mongoose/ -c third_party/mongoose/mongoose.c -o mongoose.o
clang-23 -std=c23 -Wall -Wextra -pedantic -lssl -lcrypto -I third_party/mongoose/ test.c mongoose.o -o test

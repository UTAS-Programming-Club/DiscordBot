#!/usr/bin/env sh
set -eu

clang-23 -std=gnu23 -Wall -Wextra -pedantic -I third_party/cws/src/ -c third_party/cws/src/cws.c -o cws.o
clang-23 -std=c23 -Wall -Wextra -pedantic -I third_party/cws/src/ test.c cws.o -o test

#!/usr/bin/env sh
#shellcheck disable=SC2250 # $VAR to ${VAR} is overkill
set -eu

export PREFIX="$PWD/out"
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig/:$PREFIX/lib64/pkgconfig/:${PKG_CONFIG_PATH:=}"
export CFLAGS="${CFLAGS:-}"

export AR="${AR:-ar}"
export CC="${CC:-cc}"

if [ ! -f out/lib/libgmp.a ]; then
  mkdir -p third_party/gmp/
  wget --show-progress --progress=bar:force:noscroll https://www.gmplib.org/download/gmp/gmp-6.3.0.tar.xz
  tar -xf gmp-6.3.0.tar.xz -C third_party/gmp/ --strip-components=1
  rm gmp-6.3.0.tar.xz
  (cd third_party/gmp/ && CFLAGS="$CFLAGS -std=c17" ./configure --prefix="$PREFIX/" --disable-shared)
  make -C third_party/gmp/
  make -C third_party/gmp/ install
fi

# TODO: Check if 4.0 can be used
if [ ! -f out/lib/libnettle.a ] && [ ! -f out/lib64/libnettle.a ]; then
  mkdir -p third_party/nettle/
  wget --show-progress --progress=bar:force:noscroll https://mirrors.middlendian.com/gnu/nettle/nettle-3.10.tar.gz
  tar -xf nettle-3.10.tar.gz -C third_party/nettle/ --strip-components=1
  rm nettle-3.10.tar.gz
  (cd third_party/nettle/ && CFLAGS="$CFLAGS -std=c17" ./configure --prefix="$PREFIX/" --with-include-path="$PREFIX/include/" --with-lib-path="$PREFIX/lib/" --disable-documentation --disable-shared)
  make -C third_party/nettle/
  make -C third_party/nettle/ install
fi

if [ ! -f out/lib/libgnutls.a ]; then
  mkdir -p third_party/gnutls/
  wget --show-progress --progress=bar:force:noscroll https://www.gnupg.org/ftp/gcrypt/gnutls/v3.7/gnutls-3.7.11.tar.xz
  tar -xf gnutls-3.7.11.tar.xz -C third_party/gnutls --strip-components=1
  rm gnutls-3.7.11.tar.xz
  (cd third_party/gnutls/ && CFLAGS="$CFLAGS -std=c17" LDFLAGS="-L$PREFIX/lib/" ./configure --prefix="$PREFIX/" --disable-cxx --disable-doc --disable-shared --disable-tools --with-included-libtasn1 --with-included-unistring --without-brotli --without-p11-kit --without-zlib --without-zstd)
  make -C third_party/gnutls/
  make -C third_party/gnutls/ install
fi

if [ ! -f out/lib/libtinyhttp.a ]; then
  mkdir -p out/tmp/
  # shellcheck disable=SC2086 # CFLAGS may contain spaces that should remain
  $CC -std=c23 -Ithird_party/tinyhttp/ $CFLAGS third_party/tinyhttp/chunk.c -c -o out/tmp/chunk.o
  # shellcheck disable=SC2086 # CFLAGS may contain spaces that should remain
  $CC -std=c23 -Ithird_party/tinyhttp/ $CFLAGS third_party/tinyhttp/header.c -c -o out/tmp/header.o
  # shellcheck disable=SC2086 # CFLAGS may contain spaces that should remain
  $CC -std=c23 -Ithird_party/tinyhttp/ $CFLAGS third_party/tinyhttp/http.c -c -o out/tmp/http.o
  $AR rcs out/lib/libtinyhttp.a out/tmp/chunk.o out/tmp/header.o out/tmp/http.o
  cp third_party/tinyhttp/chunk.h third_party/tinyhttp/header.h third_party/tinyhttp/http.h out/include/
fi

if [ ! -f out/lib/libcJSON.a ]; then
  # shellcheck disable=SC2086 # CFLAGS may contain spaces that should remain
  $CC -std=c23 -Ithird_party/cJSON/ $CFLAGS third_party/cJSON/cJSON.c -c -o out/tmp/cJSON.o
  $AR rcs out/lib/libcJSON.a out/tmp/cJSON.o
  cp third_party/cJSON/cJSON.h out/include/
fi

# shellcheck disable=SC2086 # CFLAGS may contain spaces that should remain
$CC -std=c23 -Wall -Wextra -pedantic -I"$PREFIX/include" -L"$PREFIX/lib" -L"$PREFIX/lib64" $CFLAGS test.c -lgnutls -lhogweed -lnettle -lgmp -ltinyhttp -lcJSON -o test

#!/usr/bin/env sh
set -eu

export PREFIX=$PWD/out
# TODO: Figure out which of PKG_CONFIG_PATH and --with-libnettle-prefix is needed (if any)
export PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig/

if [ ! -f out/lib/libgmp.a ]; then
  mkdir -p third_party/gmp/
  wget --show-progress --progress=bar:force:noscroll https://www.gmplib.org/download/gmp/gmp-6.3.0.tar.xz
  tar -xf gmp-6.3.0.tar.xz -C third_party/gmp/ --strip-components=1
  rm gmp-6.3.0.tar.xz
  (cd third_party/gmp/ && ./configure --prefix=$PREFIX/ --disable-shared)
  make -C third_party/gmp/
  make -C third_party/gmp/ install
fi

# TODO: Get libgnutls building with new versions of nettle
if [ ! -f out/lib/libnettle.a ]; then
  mkdir -p third_party/nettle/
  wget --show-progress --progress=bar:force:noscroll https://ftp.gnu.org/gnu/nettle/nettle-2.5.tar.gz
  tar -xf nettle-2.5.tar.gz -C third_party/nettle/ --strip-components=1
  rm nettle-2.5.tar.gz
  (cd third_party/nettle/ && ./configure --prefix=$PREFIX/ --disable-documentation --disable-shared)
  make -C third_party/nettle/
  make -C third_party/nettle/ install
  mv $PREFIX/lib64/* $PREFIX/lib64/
fi

if [ ! -f out/lib/libgnutls.a ]; then
  mkdir -p third_party/gnutls/
  wget --show-progress --progress=bar:force:noscroll https://mirrors.middlendian.com/gnu/gnutls/gnutls-3.1.5.tar.xz
  tar -xf gnutls-3.1.5.tar.xz -C third_party/gnutls --strip-components=1
  rm gnutls-3.1.5.tar.xz
  (cd third_party/gnutls/ && ./configure --prefix=$PREFIX/ --with-libnettle-prefix=$PREFIX/ --disable-shared)
  make -C third_party/gnutls/
  make -C third_party/gnutls/ install
fi

if [ ! -f out/lib/libmicrohttpd.a ]; then
  #mkdir -p third_party/libmicrohttpd/
  #wget --show-progress --progress=bar:force:noscroll https://mirrors.middlendian.com/gnu/libmicrohttpd/libmicrohttpd-1.0.9.tar.gz
  #tar -xf libmicrohttpd-1.0.9.tar.gz -C third_party/libmicrohttpd/ --strip-components=1
  #rm libmicrohttpd-1.0.9.tar.gz
  #(cd third_party/libmicrohttpd/ && ./configure --prefix=$PWD/../../out/ --disable-curl --disable-doc --disable-examples --disable-shared --disable-tools)
  #make -C third_party/libmicrohttpd/
  #make -C third_party/libmicrohttpd/ install
  true
fi


clang-23 -std=c23 -Wall -Wextra -pedantic test.c -o test

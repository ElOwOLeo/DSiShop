set -e
root=$(pwd)
git clone --depth 1 --recurse-submodules --shallow-submodules --branch v3.6.4 https://github.com/Mbed-TLS/mbedtls.git /tmp/mbedtls
cd /tmp/mbedtls
for name in NO_PLATFORM_ENTROPY ENTROPY_HARDWARE_ALT PLATFORM_MS_TIME_ALT; do python3 scripts/config.py set MBEDTLS_$name; done
for name in NET_C TIMING_C PSA_ITS_FILE_C PSA_CRYPTO_STORAGE_C SSL_PROTO_TLS1_3; do python3 scripts/config.py unset MBEDTLS_$name; done
mkdir -p obj "$root/mbed/lib" "$root/mbed/include"
for file in library/*.c; do
    $DEVKITARM/bin/arm-none-eabi-gcc -march=armv5te -mtune=arm946e-s -mthumb -O2 -ffunction-sections -fdata-sections -D__NDS__ -DARM9 -Iinclude -Ilibrary -c $file -o obj/$(basename $file .c).o
done
$DEVKITARM/bin/arm-none-eabi-ar rcs "$root/mbed/lib/libmbed.a" obj/*.o
cp -r include/. "$root/mbed/include/"
cd "$root"
curl -sSfL -o Makefile https://raw.githubusercontent.com/devkitPro/nds-examples/master/dswifi/autoconnect/Makefile
sed -i 's/^LIBS\b.*/LIBS := -lmbed -ldswifi9 -lnds9/; s|^LIBDIRS\b.*|LIBDIRS := $(LIBNDS) $(CURDIR)/mbed|' Makefile
make

set -e
root=$(pwd)
if [ ! -f loader/data/load.bin ]; then
    rm -rf /tmp/hbmenu /tmp/bootloader
    git clone -q https://github.com/devkitPro/nds-hb-menu.git /tmp/hbmenu
    git -C /tmp/hbmenu checkout -q 3c1f64c12da157fdd14a2d594db139f50e283261
    git clone -q https://github.com/devkitPro/nds-bootloader.git /tmp/bootloader
    git -C /tmp/bootloader checkout -q a0f819008a63f28c4994e7cc8a8ace892450bbb5
    mkdir -p loader/data loader/source /tmp/hbmenu/data
    cp /tmp/hbmenu/source/nds_loader_arm9.c /tmp/hbmenu/source/nds_loader_arm9.h loader/source/
    make -C /tmp/hbmenu/bootstub
    cp /tmp/hbmenu/data/bootstub.bin loader/data/
    make -C /tmp/bootloader LOADBIN="$root/loader/data/load.bin"
fi

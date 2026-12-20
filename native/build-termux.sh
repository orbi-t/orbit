#!/data/data/com.termux/files/usr/bin/bash
set -e
echo "This project must be built in x86_64 Linux with OpenOrbis Toolchain."
echo "Termux/Android ARM64 is used to manage/upload the source, not run the PS4 compiler."
echo "On the Linux builder:"
echo '  export OO_PS4_TOOLCHAIN="$HOME/OpenOrbis-PS4-Toolchain"'
echo '  make clean && make'

#/bin/sh

# Grab the QEMU binary, depends on if we're in WSL or not
QEMU_BINARY=""
if [ -f /proc/version ] && grep -qi microsoft /proc/version; then
	QEMU_BINARY=qemu-system-aarch64.exe
	export QEMU_IP=$(cat /etc/resolv.conf | grep nameserver | awk '{print $2}')
else
	QEMU_BINARY=qemu-system-aarch64
fi

# Add the debug args if -debug is passed into the script
DEBUG_ARGS=""
if [ "$1" = "-debug" ]; then
	DEBUG_ARGS="-S -gdb tcp::1234"
fi

# Grab the build directory absolute path wrt. current script path
SCRIPT_DIR="$( cd "$( dirname "$0" )" && pwd )"
BUILD_DIR="$SCRIPT_DIR/../build"

# Assemble the QEMU command
$QEMU_BINARY $DEBUG_ARGS -M raspi4b -kernel "$BUILD_DIR/kernel8.img" \
	-chardev stdio,id=char1,logfile="$BUILD_DIR/UART0.log",signal=on \
	-serial chardev:char1 -no-reboot \
   -dtb bcm2711-rpi-4-b.dtb

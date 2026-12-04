# NBoot

**NBoot** is a lightweight x86_64 UEFI bootloader written in C using GNU-EFI. It provides a configurable boot menu and can launch Linux kernels through their EFI stub.

## Features

- x86_64 UEFI support
- Linux EFI-stub kernel loading
- Initramfs support
- Interactive boot menu
- Up to 8 configurable boot entries
- Per-entry kernel arguments
- `nboot.cfg` configuration file
- Keyboard navigation (Up/Down and Enter)
- GNU-EFI-based build system

## Project Structure

```text
NBoot/
├── build/
│   └── EFI/
│       └── BOOT/
│           ├── BOOTX64.EFI
│           ├── nboot.cfg
│           ├── vmlinuz
│           └── initrd.img
├── include/
│   └── nboot.h
├── src/
│   ├── main.c
│   └── loader.c
├── Makefile
├── LICENSE
└── README.md
```

## Requirements

- x86_64 Linux system
- GCC
- GNU-EFI development files
- GNU Make
- QEMU and OVMF (optional, for testing)

## Build

Install the required build tools and GNU-EFI development package for your Linux distribution.

Then build NBoot from the project directory:

```bash
make
```

The generated EFI application is:

```text
build/EFI/BOOT/BOOTX64.EFI
```

## Configuration

NBoot reads its configuration from:

```text
build/EFI/BOOT/nboot.cfg
```

Example configuration:

```ini
[entry]
title=Linux Default
kernel=\EFI\BOOT\vmlinuz
initrd=\EFI\BOOT\initrd.img
args=quiet loglevel=3

[entry]
title=Linux Recovery
kernel=\EFI\BOOT\vmlinuz
initrd=\EFI\BOOT\initrd.img
args=single
```

Each `[entry]` defines a boot menu entry.

| Setting | Description |
|---|---|
| `title` | Name displayed in the boot menu |
| `kernel` | EFI-stub Linux kernel path |
| `initrd` | Initramfs path |
| `args` | Kernel command-line arguments |

NBoot supports up to 8 boot entries.

## Boot Menu

The boot menu allows users to:

- Navigate entries using the Up and Down arrow keys.
- Select an entry using Enter.
- Boot Linux with the arguments defined in `nboot.cfg`.

## Testing with QEMU

You can test NBoot using QEMU and OVMF firmware.

Example:

```bash
cp /usr/share/OVMF/OVMF_VARS_4M.fd build/OVMF_VARS.fd

qemu-system-x86_64 \
  -machine q35 \
  -m 512M \
  -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
  -drive if=pflash,format=raw,file=build/OVMF_VARS.fd \
  -drive format=raw,file=fat:rw:./build
```

Make sure the EFI application, configuration file, kernel, and initramfs are present in the expected directory structure.

## Current Status

NBoot has been tested with QEMU and OVMF. The tested configuration successfully displays the boot menu and launches a Linux EFI-stub kernel with an initramfs.

Reaching the initramfs shell is confirmed; this does not mean a complete Linux distribution boot is provided by NBoot itself.

## Version

**1.0**

## License

See the [LICENSE](LICENSE) file.

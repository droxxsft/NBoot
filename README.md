# NBoot 1.0

NBoot is an experimental x86_64 UEFI Linux boot manager written in C using GNU-EFI.

## Project layout

```text
NBoot/
├── src/
│   ├── main.c
│   └── loader.c
├── include/
│   └── nboot.h
├── build/
│   ├── nbootx64.efi
│   └── EFI/BOOT/
│       ├── BOOTX64.EFI
│       ├── vmlinuz
│       └── initrd.img
├── Makefile
└── README.md
```

Place the matching x86_64 Linux kernel EFI-stub image named `vmlinuz` and its initramfs named `initrd.img` in the same directory as `BOOTX64.EFI` (normally `EFI/BOOT/`) on the EFI System Partition.

## Build on Linux Mint

The project expects GNU-EFI headers, libraries, linker script, and startup object to be installed. On Debian/Ubuntu-family systems, the package is commonly named `gnu-efi`.

```sh
make
```

The build creates:

- `build/nbootx64.efi`
- `build/EFI/BOOT/BOOTX64.EFI`

`BOOTX64.EFI` is copied byte-for-byte from `nbootx64.efi`.

If GNU-EFI is installed in a non-standard location, override `EFI_INC`, `EFI_ARCH_INC`, `EFI_LIBDIR`, `EFI_CRT`, and `EFI_LDS` on the make command line.

## Runtime behavior

NBoot obtains the filesystem associated with the EFI device from which it was launched. It then:

1. Reads `\\EFI\\BOOT\\vmlinuz` into memory.
2. Checks that `\\EFI\\BOOT\\initrd.img` exists.
3. asks UEFI to load the kernel as an EFI image.
4. Sets the kernel EFI load options to `initrd=\\NBoot\\initrd.img`.
5. Starts the kernel image.

This requires an x86_64 Linux kernel built with a usable EFI stub. A normal compressed kernel image without a compatible EFI stub will not load through this path. Secure Boot may also reject unsigned EFI images.

This is an early experimental loader, not a production boot manager. Test it in a virtual machine first. Do not overwrite your existing boot files or modify your only working boot entry.

## Current scope

- x86_64 UEFI application only.
- No IA32 build in this release.
- `vmlinux32` is not included.
- The kernel and initramfs are user-supplied; they are not bundled in this source archive.


## Build with the helper script

Run:

```sh
chmod +x build.sh
./build.sh
```

The script cleans and rebuilds the x86_64 EFI application, then verifies that
`build/EFI/BOOT/BOOTX64.EFI` is byte-for-byte identical to
`build/nbootx64.efi`.

For the current fixed-path loader, put `vmlinuz` and `initrd.img` in the
`EFI/BOOT/` directory alongside `BOOTX64.EFI`.

## Linux EFI stub note

NBoot associates the in-memory kernel image with its EFI file-system device
path before calling `LoadImage()`. This allows the Linux EFI stub to locate
the filesystem used for the `initrd=` load option. Kernel/initrd compatibility
still depends on the supplied kernel build and its EFI-stub configuration.

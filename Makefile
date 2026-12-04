# NBoot 1.0 - x86_64 UEFI application
# GNU-EFI build for Linux Mint / Ubuntu-family systems.

ARCH       := x86_64
TARGET     := build/nbootx64.efi
SO_TARGET  := build/nbootx64.so
OBJS       := build/main.o build/loader.o

CC         ?= gcc
LD         ?= ld
OBJCOPY    ?= objcopy

EFI_INC    ?= /usr/include/efi
EFI_ARCH_INC ?= /usr/include/efi/$(ARCH)
EFI_LIBDIR ?= /usr/lib
EFI_CRT    ?= $(firstword $(wildcard /usr/lib/crt0-efi-x86_64.o /usr/lib64/crt0-efi-x86_64.o /usr/lib/gnuefi/crt0-efi-x86_64.o))
EFI_LDS    ?= $(firstword $(wildcard /usr/lib/elf_x86_64_efi.lds /usr/lib64/elf_x86_64_efi.lds /usr/lib/gnuefi/elf_x86_64_efi.lds))

CFLAGS := -I$(EFI_INC) -I$(EFI_ARCH_INC) -Iinclude \
          -DEFI_FUNCTION_WRAPPER -fpic -ffreestanding \
          -fno-stack-protector -fno-stack-check -fshort-wchar \
          -mno-red-zone -maccumulate-outgoing-args \
          -Wall -Wextra -Wno-unused-parameter -std=c11 -O2

.PHONY: all clean check-paths install-layout

all: check-paths $(TARGET) install-layout

check-paths:
	@test -n "$(EFI_CRT)" || (echo "GNU-EFI CRT not found. Install gnu-efi." && exit 1)
	@test -n "$(EFI_LDS)" || (echo "GNU-EFI linker script not found. Install gnu-efi." && exit 1)
	@test -f "$(EFI_INC)/efi.h" || (echo "EFI headers not found. Install gnu-efi." && exit 1)

build:
	mkdir -p build

build/%.o: src/%.c include/nboot.h | build
	$(CC) $(CFLAGS) -c $< -o $@

$(SO_TARGET): $(OBJS) | build
	$(LD) -nostdlib -znocombreloc -T $(EFI_LDS) -shared -Bsymbolic \
		-L$(EFI_LIBDIR) $(EFI_CRT) $(OBJS) -lefi -lgnuefi -o $@

$(TARGET): $(SO_TARGET)
	$(OBJCOPY) -j .text -j .sdata -j .data -j .rodata \
		-j .dynamic -j .dynsym -j .rel -j .rela -j .rel.* \
		-j .rela.* -j .reloc --target=efi-app-x86_64 --subsystem=10 \
		$< $@

install-layout: $(TARGET)
	mkdir -p build/EFI/BOOT
	cp -f $(TARGET) build/EFI/BOOT/BOOTX64.EFI

clean:
	rm -f build/*.o build/*.so build/*.efi
	rm -f build/EFI/BOOT/BOOTX64.EFI

#ifndef NBOOT_H
#define NBOOT_H

#include <efi.h>
#include <efilib.h>

#define NBOOT_MAX_ENTRIES 8
#define NBOOT_TITLE_SIZE  64
#define NBOOT_PATH_SIZE   260
#define NBOOT_ARGS_SIZE   512

typedef struct {
    CHAR16 title[NBOOT_TITLE_SIZE];
    CHAR16 kernel[NBOOT_PATH_SIZE];
    CHAR16 initrd[NBOOT_PATH_SIZE];
    CHAR16 args[NBOOT_ARGS_SIZE];
} NBOOT_ENTRY;

EFI_STATUS NBootStartLinux(EFI_HANDLE image_handle);
VOID WaitForKey(VOID);

#endif

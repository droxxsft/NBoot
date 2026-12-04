#include <efi.h>
#include <efilib.h>
#include "nboot.h"

EFI_STATUS EFIAPI
efi_main(EFI_HANDLE image_handle, EFI_SYSTEM_TABLE *system_table)
{
    EFI_STATUS status;

    InitializeLib(image_handle, system_table);

    Print(L"\r\n");
    Print(L"  _   _ ____             _   \r\n");
    Print(L" | \\ | | __ )  ___   ___ | |_ \r\n");
    Print(L" |  \\| |  _ \\ / _ \\ / _ \\| __|\r\n");
    Print(L" | |\\  | |_) | (_) | (_) | |_ \r\n");
    Print(L" |_| \\_|____/ \\___/ \\___/ \\__|\r\n");
    Print(L"             NBoot 1.0 - x64\r\n\r\n");

    status = NBootStartLinux(image_handle);

    if (EFI_ERROR(status)) {
        Print(L"\r\n[NBoot] Boot process returned an error: %r\r\n", status);
        Print(L"[NBoot] Press any key to return to firmware.\r\n");
        WaitForKey();
    }

    return status;
}

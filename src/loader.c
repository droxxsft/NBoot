#include <efi.h>
#include <efilib.h>
#include "nboot.h"

#define CONFIG_PATH L"\\EFI\\BOOT\\nboot.cfg"

static UINTN StrLen16(const CHAR16 *s)
{
    UINTN n = 0;
    while (s && s[n]) n++;
    return n;
}

static VOID Copy16(CHAR16 *dst, UINTN cap, const CHAR16 *src)
{
    UINTN i = 0;

    if (!dst || cap == 0) return;

    while (src && src[i] && i + 1 < cap) {
        dst[i] = src[i];
        i++;
    }

    dst[i] = 0;
}

static VOID Append16(CHAR16 *dst, UINTN cap, const CHAR16 *src)
{
    UINTN len = StrLen16(dst);
    UINTN i = 0;

    if (len >= cap) return;

    while (src && src[i] && len + 1 < cap) {
        dst[len++] = src[i++];
    }

    dst[len] = 0;
}

static VOID TrimAscii(CHAR8 *s)
{
    UINTN len = 0;
    UINTN start = 0;
    UINTN i;

    while (s[len]) len++;

    while (start < len &&
           (s[start] == ' ' || s[start] == '\t' ||
            s[start] == '\r' || s[start] == '\n')) {
        start++;
    }

    while (len > start &&
           (s[len - 1] == ' ' || s[len - 1] == '\t' ||
            s[len - 1] == '\r' || s[len - 1] == '\n')) {
        len--;
    }

    if (start) {
        for (i = 0; i <= len - start; i++)
            s[i] = s[start + i];
    }

    s[len - start] = 0;
}

static VOID AsciiTo16(CHAR16 *dst, UINTN cap, const CHAR8 *src)
{
    UINTN i = 0;

    if (!dst || cap == 0) return;

    while (src && src[i] && i + 1 < cap) {
        dst[i] = (UINT8)src[i];
        i++;
    }

    dst[i] = 0;
}

static EFI_STATUS ReadWholeFile(
    EFI_FILE_HANDLE root,
    CHAR16 *path,
    VOID **buffer,
    UINTN *buffer_size)
{
    EFI_STATUS status;
    EFI_FILE_HANDLE file = NULL;
    EFI_FILE_INFO *info = NULL;
    UINTN info_size = 0;
    UINTN read_size;
    VOID *data = NULL;

    *buffer = NULL;
    *buffer_size = 0;

    status = uefi_call_wrapper(root->Open, 5, root, &file, path,
                               EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(status))
        return status;

    status = uefi_call_wrapper(file->GetInfo, 4, file,
                               &gEfiFileInfoGuid, &info_size, NULL);

    if (status != EFI_BUFFER_TOO_SMALL) {
        uefi_call_wrapper(file->Close, 1, file);
        return EFI_ERROR(status) ? status : EFI_LOAD_ERROR;
    }

    status = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData,
                               info_size, (VOID **)&info);

    if (EFI_ERROR(status)) {
        uefi_call_wrapper(file->Close, 1, file);
        return status;
    }

    status = uefi_call_wrapper(file->GetInfo, 4, file,
                               &gEfiFileInfoGuid, &info_size, info);

    if (EFI_ERROR(status)) {
        uefi_call_wrapper(BS->FreePool, 1, info);
        uefi_call_wrapper(file->Close, 1, file);
        return status;
    }

    if (info->FileSize == 0 ||
        info->FileSize > (UINT64)(~(UINTN)0)) {
        uefi_call_wrapper(BS->FreePool, 1, info);
        uefi_call_wrapper(file->Close, 1, file);
        return EFI_BAD_BUFFER_SIZE;
    }

    *buffer_size = (UINTN)info->FileSize;

    uefi_call_wrapper(BS->FreePool, 1, info);

    status = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData,
                               *buffer_size + 1, &data);

    if (EFI_ERROR(status)) {
        uefi_call_wrapper(file->Close, 1, file);
        *buffer_size = 0;
        return status;
    }

    read_size = *buffer_size;

    status = uefi_call_wrapper(file->Read, 3, file, &read_size, data);

    uefi_call_wrapper(file->Close, 1, file);

    if (EFI_ERROR(status) || read_size != *buffer_size) {
        uefi_call_wrapper(BS->FreePool, 1, data);
        *buffer_size = 0;
        return EFI_ERROR(status) ? status : EFI_DEVICE_ERROR;
    }

    ((CHAR8 *)data)[read_size] = 0;
    *buffer = data;

    return EFI_SUCCESS;
}

static EFI_STATUS CheckFileExists(EFI_FILE_HANDLE root, CHAR16 *path)
{
    EFI_STATUS status;
    EFI_FILE_HANDLE file = NULL;

    status = uefi_call_wrapper(root->Open, 5, root, &file, path,
                               EFI_FILE_MODE_READ, 0);

    if (EFI_ERROR(status))
        return status;

    uefi_call_wrapper(file->Close, 1, file);
    return EFI_SUCCESS;
}

/*
 * Configuration format:
 *
 * [entry]
 * title=Linux
 * kernel=\EFI\BOOT\vmlinuz
 * initrd=\EFI\BOOT\initrd.img
 * args=quiet loglevel=3
 */

static UINTN ParseConfig(VOID *data, UINTN size,
                         NBOOT_ENTRY *entries, UINTN max_entries)
{
    CHAR8 line[768];
    CHAR8 *text = (CHAR8 *)data;
    UINTN pos = 0;
    UINTN count = 0;
    INTN current = -1;

    while (pos < size) {
        UINTN n = 0;
        CHAR8 *eq;
        CHAR8 *key;
        CHAR8 *value;

        while (pos < size && text[pos] != '\n' &&
               n + 1 < sizeof(line)) {
            line[n++] = text[pos++];
        }

        if (pos < size && text[pos] == '\n')
            pos++;

        line[n] = 0;
        TrimAscii(line);

        if (line[0] == 0 || line[0] == '#' || line[0] == ';')
            continue;

        if (line[0] == '[') {
            if (count >= max_entries)
                break;

            if (line[1] == 'e' && line[2] == 'n' &&
                line[3] == 't' && line[4] == 'r' &&
                line[5] == 'y' && line[6] == ']') {

                current = (INTN)count++;
                entries[current].title[0] = 0;
                entries[current].kernel[0] = 0;
                entries[current].initrd[0] = 0;
                entries[current].args[0] = 0;
            } else {
                current = -1;
            }

            continue;
        }

        if (current < 0)
            continue;

        eq = line;

        while (*eq && *eq != '=')
            eq++;

        if (*eq != '=')
            continue;

        *eq = 0;
        key = line;
        value = eq + 1;

        TrimAscii(key);
        TrimAscii(value);

        if (key[0] == 't' && key[1] == 'i' &&
            key[2] == 't' && key[3] == 'l' &&
            key[4] == 'e') {
            AsciiTo16(entries[current].title,
                      NBOOT_TITLE_SIZE, value);
        }
        else if (key[0] == 'k' && key[1] == 'e' &&
                 key[2] == 'r' && key[3] == 'n' &&
                 key[4] == 'e' && key[5] == 'l') {
            AsciiTo16(entries[current].kernel,
                      NBOOT_PATH_SIZE, value);
        }
        else if (key[0] == 'i' && key[1] == 'n' &&
                 key[2] == 'i' && key[3] == 't' &&
                 key[4] == 'r' && key[5] == 'd') {
            AsciiTo16(entries[current].initrd,
                      NBOOT_PATH_SIZE, value);
        }
        else if (key[0] == 'a' && key[1] == 'r' &&
                 key[2] == 'g' && key[3] == 's') {
            AsciiTo16(entries[current].args,
                      NBOOT_ARGS_SIZE, value);
        }
    }

    return count;
}

static VOID SetDefaultEntry(NBOOT_ENTRY *entry)
{
    Copy16(entry->title, NBOOT_TITLE_SIZE, L"Linux Default");
    Copy16(entry->kernel, NBOOT_PATH_SIZE,
           L"\\EFI\\BOOT\\vmlinuz");
    Copy16(entry->initrd, NBOOT_PATH_SIZE,
           L"\\EFI\\BOOT\\initrd.img");
    Copy16(entry->args, NBOOT_ARGS_SIZE, L"");
}

static UINTN ShowBootMenu(NBOOT_ENTRY *entries, UINTN count)
{
    UINTN selected = 0;
    EFI_INPUT_KEY key;

    if (count == 0)
        return 0;

    while (1) {
        UINTN i;

        uefi_call_wrapper(ST->ConOut->ClearScreen, 1, ST->ConOut);

        Print(L"\r\n");
        Print(L"  NBoot 1.0 - Boot Menu\r\n");
        Print(L"  ---------------------\r\n\r\n");

        for (i = 0; i < count; i++) {
            if (i == selected)
                Print(L"  > %s\r\n", entries[i].title);
            else
                Print(L"    %s\r\n", entries[i].title);
        }

        Print(L"\r\n  Use UP/DOWN and ENTER to boot.\r\n");

        uefi_call_wrapper(BS->WaitForEvent, 3, 1,
                          &ST->ConIn->WaitForKey, &i);

        if (EFI_ERROR(uefi_call_wrapper(
                ST->ConIn->ReadKeyStroke, 2, ST->ConIn, &key))) {
            continue;
        }

        if (key.ScanCode == SCAN_UP) {
            if (selected > 0)
                selected--;
            else
                selected = count - 1;
        }
        else if (key.ScanCode == SCAN_DOWN) {
            selected = (selected + 1) % count;
        }
        else if (key.UnicodeChar == CHAR_CARRIAGE_RETURN) {
            return selected;
        }
    }
}

static EFI_STATUS BootEntry(EFI_HANDLE image_handle,
                            EFI_HANDLE device_handle,
                            NBOOT_ENTRY *entry)
{
    EFI_STATUS status;
    EFI_DEVICE_PATH *kernel_path = NULL;
    EFI_HANDLE kernel_handle = NULL;
    EFI_LOADED_IMAGE *kernel_image = NULL;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *filesystem = NULL;
    EFI_FILE_HANDLE root = NULL;
    VOID *kernel_buffer = NULL;
    UINTN kernel_size = 0;
    CHAR16 *options = NULL;
    UINTN options_chars;
    UINTN initrd_len;
    UINTN args_len;

    status = uefi_call_wrapper(BS->HandleProtocol, 3,
                               device_handle, &FileSystemProtocol,
                               (VOID **)&filesystem);

    if (EFI_ERROR(status))
        return status;

    status = uefi_call_wrapper(filesystem->OpenVolume, 2,
                               filesystem, &root);

    if (EFI_ERROR(status))
        return status;

    status = ReadWholeFile(root, entry->kernel,
                           &kernel_buffer, &kernel_size);

    if (EFI_ERROR(status)) {
        Print(L"[NBoot] Cannot read kernel: %s (%r)\r\n",
              entry->kernel, status);
        uefi_call_wrapper(root->Close, 1, root);
        return status;
    }

    if (entry->initrd[0]) {
        status = CheckFileExists(root, entry->initrd);

        if (EFI_ERROR(status)) {
            Print(L"[NBoot] Initrd not found: %s\r\n", entry->initrd);
            uefi_call_wrapper(root->Close, 1, root);
            uefi_call_wrapper(BS->FreePool, 1, kernel_buffer);
            return status;
        }
    }

    uefi_call_wrapper(root->Close, 1, root);

    kernel_path = FileDevicePath(device_handle, entry->kernel);

    if (kernel_path == NULL) {
        uefi_call_wrapper(BS->FreePool, 1, kernel_buffer);
        return EFI_OUT_OF_RESOURCES;
    }

    status = uefi_call_wrapper(BS->LoadImage, 6, TRUE,
                               image_handle, kernel_path,
                               kernel_buffer, kernel_size,
                               &kernel_handle);

    uefi_call_wrapper(BS->FreePool, 1, kernel_path);
    uefi_call_wrapper(BS->FreePool, 1, kernel_buffer);

    if (EFI_ERROR(status)) {
        Print(L"[NBoot] LoadImage failed: %r\r\n", status);
        return status;
    }

    status = uefi_call_wrapper(BS->HandleProtocol, 3,
                               kernel_handle, &LoadedImageProtocol,
                               (VOID **)&kernel_image);

    if (EFI_ERROR(status)) {
        uefi_call_wrapper(BS->UnloadImage, 1, kernel_handle);
        return status;
    }

    initrd_len = StrLen16(entry->initrd);
    args_len = StrLen16(entry->args);

    options_chars = 1;

    if (initrd_len)
        options_chars += 7 + initrd_len;

    if (args_len)
        options_chars += (initrd_len ? 1 : 0) + args_len;

    status = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData,
                               options_chars * sizeof(CHAR16),
                               (VOID **)&options);

    if (EFI_ERROR(status)) {
        uefi_call_wrapper(BS->UnloadImage, 1, kernel_handle);
        return status;
    }

    options[0] = 0;

    if (initrd_len) {
        Append16(options, options_chars, L"initrd=");
        Append16(options, options_chars, entry->initrd);
    }

    if (args_len) {
        if (initrd_len)
            Append16(options, options_chars, L" ");

        Append16(options, options_chars, entry->args);
    }

    kernel_image->LoadOptions = options;
    kernel_image->LoadOptionsSize =
        (UINT32)(StrLen16(options) + 1) * sizeof(CHAR16);

    Print(L"\r\n[NBoot] Starting: %s\r\n", entry->title);
    Print(L"[NBoot] Kernel: %s\r\n", entry->kernel);
    Print(L"[NBoot] Arguments: %s\r\n", options);

    status = uefi_call_wrapper(BS->StartImage, 3,
                               kernel_handle, NULL, NULL);

    Print(L"\r\n[NBoot] Kernel returned: %r\r\n", status);

    uefi_call_wrapper(BS->FreePool, 1, options);
    uefi_call_wrapper(BS->UnloadImage, 1, kernel_handle);

    return status;
}

EFI_STATUS NBootStartLinux(EFI_HANDLE image_handle)
{
    EFI_STATUS status;
    EFI_LOADED_IMAGE *loaded_image = NULL;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *filesystem = NULL;
    EFI_FILE_HANDLE root = NULL;
    VOID *config_data = NULL;
    UINTN config_size = 0;
    NBOOT_ENTRY entries[NBOOT_MAX_ENTRIES];
    UINTN count = 0;
    UINTN selected;

    status = uefi_call_wrapper(BS->HandleProtocol, 3,
                               image_handle, &LoadedImageProtocol,
                               (VOID **)&loaded_image);

    if (EFI_ERROR(status))
        return status;

    status = uefi_call_wrapper(BS->HandleProtocol, 3,
                               loaded_image->DeviceHandle,
                               &FileSystemProtocol,
                               (VOID **)&filesystem);

    if (EFI_ERROR(status))
        return status;

    status = uefi_call_wrapper(filesystem->OpenVolume, 2,
                               filesystem, &root);

    if (EFI_ERROR(status))
        return status;

    status = ReadWholeFile(root, CONFIG_PATH,
                           &config_data, &config_size);

    uefi_call_wrapper(root->Close, 1, root);

    if (!EFI_ERROR(status)) {
        count = ParseConfig(config_data, config_size,
                             entries, NBOOT_MAX_ENTRIES);

        uefi_call_wrapper(BS->FreePool, 1, config_data);
    }

    if (count == 0) {
        Print(L"[NBoot] nboot.cfg missing or invalid. Using defaults.\r\n");
        SetDefaultEntry(&entries[0]);
        count = 1;
    }

    selected = ShowBootMenu(entries, count);

    return BootEntry(image_handle, loaded_image->DeviceHandle,
                     &entries[selected]);
}

VOID WaitForKey(VOID)
{
    EFI_INPUT_KEY key;
    UINTN event_index = 0;

    uefi_call_wrapper(BS->WaitForEvent, 3, 1,
                      &ST->ConIn->WaitForKey, &event_index);

    uefi_call_wrapper(ST->ConIn->ReadKeyStroke, 2,
                      ST->ConIn, &key);
}

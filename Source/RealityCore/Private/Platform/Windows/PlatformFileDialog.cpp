// Adapted from PlatformFileDialog of the previous editor of the author (C) Brayan Rivas.
#include <RealityCore/Platform/PlatformFileDialog.h>

#include <RealityCore/Platform/Utf8.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <objbase.h>
#include <shobjidl.h>

#include <string>

namespace reality::core
{

namespace
{

std::wstring ToWide(std::string_view utf8)
{
    const int size = static_cast<int>(utf8.size());
    const int length = utf8.empty() ? 0 : MultiByteToWideChar(CP_UTF8, 0, utf8.data(), size, nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length > 0 ? length : 0), L'\0');
    if (length > 0)
    {
        MultiByteToWideChar(CP_UTF8, 0, utf8.data(), size, wide.data(), length);
    }
    return wide;
}

std::optional<std::vector<std::filesystem::path>> Show(std::string_view title, std::string_view patterns,
                                                       DWORD extraOptions)
{
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    std::optional<std::vector<std::filesystem::path>> result;
    IFileOpenDialog* dialog = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
    {
        result.emplace();
        DWORD options = 0;
        dialog->GetOptions(&options);
        dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_ALLOWMULTISELECT | FOS_NOCHANGEDIR | extraOptions);
        dialog->SetTitle(ToWide(title).c_str());
        const std::wstring spec = ToWide(patterns);
        const COMDLG_FILTERSPEC filters[] = {{L"Supported files", spec.c_str()}, {L"All files", L"*.*"}};
        if (!spec.empty())
        {
            dialog->SetFileTypes(2, filters);
        }
        IShellItemArray* items = nullptr;
        if (dialog->Show(GetActiveWindow()) == S_OK && SUCCEEDED(dialog->GetResults(&items)))
        {
            DWORD count = 0;
            items->GetCount(&count);
            for (DWORD index = 0; index < count; ++index)
            {
                IShellItem* item = nullptr;
                if (FAILED(items->GetItemAt(index, &item)))
                {
                    continue;
                }
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
                {
                    result->emplace_back(path);
                    CoTaskMemFree(path);
                }
                item->Release();
            }
            items->Release();
        }
        dialog->Release();
    }
    if (SUCCEEDED(initialized))
    {
        CoUninitialize();
    }
    return result;
}

} // namespace

std::optional<std::vector<std::filesystem::path>> PlatformFileDialog::OpenFiles(std::string_view title,
                                                                                std::string_view patterns)
{
    return Show(title, patterns, FOS_FILEMUSTEXIST);
}

std::optional<std::vector<std::filesystem::path>> PlatformFileDialog::OpenFolders(std::string_view title)
{
    return Show(title, {}, FOS_PICKFOLDERS);
}

} // namespace reality::core

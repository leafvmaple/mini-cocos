#include "platform/win32/ZCFileUtilsWin32.h"

#include <Windows.h>

#if defined(ZOCOS_FREESTANDING)
#include <PathCch.h>
#else
#include <filesystem>
#include <system_error>
#endif

namespace zocos {

FileUtils& FileUtils::getInstance() {
    static FileUtilsWin32 instance;
    return instance;
}

namespace {

mstd::wstring utf8ToWide(const mstd::string& input) {
    if (input.empty()) {
        return {};
    }

    const int requiredCount = MultiByteToWideChar(CP_UTF8, 0, input.c_str(), -1, nullptr, 0);
    if (requiredCount <= 1) {
        return {};
    }

    mstd::wstring wide(static_cast<mstd::size_t>(requiredCount), L'\0');
    const int convertedCount =
        MultiByteToWideChar(CP_UTF8, 0, input.c_str(), -1, wide.data(), requiredCount);
    if (convertedCount != requiredCount) {
        return {};
    }

    // Drop the trailing NUL that MultiByteToWideChar counts in `requiredCount`.
    wide.resize(wide.size() - 1);
    for (auto& ch : wide)
        if (ch == L'/') ch = L'\\';
    return wide;
}

#if defined(ZOCOS_FREESTANDING)
mstd::string wideToUtf8(const wchar_t* wide) {
    const int count = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
    if (count <= 1)
        return {};
    mstd::string utf8(static_cast<mstd::size_t>(count), '\0');
    if (!WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8.data(), count, nullptr, nullptr))
        return {};
    utf8.resize(utf8.size() - 1);
    for (auto& ch : utf8)
        if (ch == '\\') ch = '/';
    return utf8;
}

bool removeDirectoryTree(const mstd::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES)
        return GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;
    if (!(attributes & FILE_ATTRIBUTE_DIRECTORY))
        return false;
    // Remove junctions/links themselves; never follow them into another tree.
    if (attributes & FILE_ATTRIBUTE_REPARSE_POINT)
        return RemoveDirectoryW(path.c_str()) != 0;
    WIN32_FIND_DATAW entry{};
    const auto pattern = path + L"\\*";
    const HANDLE search = FindFirstFileW(pattern.c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND && RemoveDirectoryW(path.c_str());
    bool ok = true;
    do {
        if (!lstrcmpW(entry.cFileName, L".") || !lstrcmpW(entry.cFileName, L".."))
            continue;
        const auto child = path + L"\\" + entry.cFileName;
        ok = (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                 ? removeDirectoryTree(child)
                 : DeleteFileW(child.c_str()) != 0;
        if (!ok)
            break;
    } while (FindNextFileW(search, &entry));
    if (ok && GetLastError() != ERROR_NO_MORE_FILES)
        ok = false;
    FindClose(search);
    return ok && RemoveDirectoryW(path.c_str()) != 0;
}
#endif

} // namespace

bool FileUtilsWin32::readBinaryFileImpl(const mstd::string& path,
                                        mstd::vector<unsigned char>& outData) const {
    const mstd::wstring widePath = utf8ToWide(path);
    if (widePath.empty()) {
        return false;
    }

    HANDLE file = CreateFileW(widePath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0) {
        CloseHandle(file);
        return false;
    }

    if (size.QuadPart == 0) {
        CloseHandle(file);
        outData.clear();
        return true;
    }

    const auto maxSize = static_cast<unsigned long long>(mstd::numeric_limits<mstd::size_t>::max());
    if (static_cast<unsigned long long>(size.QuadPart) > maxSize) {
        CloseHandle(file);
        return false;
    }

    outData.resize(static_cast<mstd::size_t>(size.QuadPart));
    mstd::size_t totalRead = 0;

    while (totalRead < outData.size()) {
        const mstd::size_t remaining = outData.size() - totalRead;
        const DWORD toRead = remaining > static_cast<mstd::size_t>(mstd::numeric_limits<DWORD>::max())
                                 ? mstd::numeric_limits<DWORD>::max()
                                 : static_cast<DWORD>(remaining);

        DWORD readNow = 0;
        if (!ReadFile(file, outData.data() + totalRead, toRead, &readNow, nullptr)) {
            outData.clear();
            CloseHandle(file);
            return false;
        }

        if (readNow == 0) {
            break;
        }

        totalRead += static_cast<mstd::size_t>(readNow);
    }

    CloseHandle(file);

    if (totalRead != outData.size()) {
        outData.resize(totalRead);
    }

    return true;
}

bool FileUtilsWin32::writeBinaryFileImpl(const mstd::string& path, const unsigned char* data,
                                         mstd::size_t size) const {
    if (size > 0 && !data) {
        return false;
    }

    const mstd::wstring widePath = utf8ToWide(path);
    if (widePath.empty()) {
        return false;
    }

    HANDLE file = CreateFileW(widePath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    mstd::size_t totalWritten = 0;
    while (totalWritten < size) {
        const mstd::size_t remaining = size - totalWritten;
        const DWORD toWrite = remaining > static_cast<mstd::size_t>(mstd::numeric_limits<DWORD>::max())
                                  ? mstd::numeric_limits<DWORD>::max()
                                  : static_cast<DWORD>(remaining);

        DWORD writtenNow = 0;
        if (!WriteFile(file, data + totalWritten, toWrite, &writtenNow, nullptr)) {
            CloseHandle(file);
            return false;
        }

        if (writtenNow == 0) {
            break;
        }

        totalWritten += static_cast<mstd::size_t>(writtenNow);
    }

    const bool flushed = FlushFileBuffers(file) != 0;
    CloseHandle(file);
    return flushed && totalWritten == size;
}

mstd::string FileUtilsWin32::parentPathImpl(const mstd::string& path) const {
#if defined(ZOCOS_FREESTANDING)
    auto wide = utf8ToWide(normalizePathImpl(path));
    if (wide.empty() || FAILED(PathCchRemoveFileSpec(wide.data(), wide.size() + 1)))
        return {};
    return wideToUtf8(wide.c_str());
#else
    const std::filesystem::path fsPath = std::filesystem::u8path(path.c_str()).lexically_normal();
    const std::string generic = fsPath.parent_path().generic_string();
    return mstd::string(generic.c_str(), generic.size());
#endif
}

bool FileUtilsWin32::isAbsolutePathImpl(const mstd::string& path) const {
#if defined(ZOCOS_FREESTANDING)
    const auto slash = [](char ch) { return ch == '/' || ch == '\\'; };
    return (path.size() >= 2 && slash(path[0]) && slash(path[1])) ||
           (path.size() >= 3 && ((path[0] >= 'A' && path[0] <= 'Z') ||
                                (path[0] >= 'a' && path[0] <= 'z')) &&
            path[1] == ':' && slash(path[2]));
#else
    const std::filesystem::path fsPath = std::filesystem::u8path(path.c_str());
    return fsPath.is_absolute();
#endif
}

bool FileUtilsWin32::isFileExistImpl(const mstd::string& path) const {
#if defined(ZOCOS_FREESTANDING)
    const auto wide = utf8ToWide(path);
    const DWORD attributes = wide.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(wide.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
#else
    std::error_code ec;
    const std::filesystem::path fsPath = std::filesystem::u8path(path.c_str());
    if (!std::filesystem::exists(fsPath, ec) || ec) {
        return false;
    }
    return std::filesystem::is_regular_file(fsPath, ec) && !ec;
#endif
}

bool FileUtilsWin32::isDirectoryExistImpl(const mstd::string& path) const {
#if defined(ZOCOS_FREESTANDING)
    const auto wide = utf8ToWide(path);
    const DWORD attributes = wide.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(wide.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
#else
    std::error_code ec;
    const std::filesystem::path fsPath = std::filesystem::u8path(path.c_str());
    return std::filesystem::is_directory(fsPath, ec) && !ec;
#endif
}

mstd::uintmax_t FileUtilsWin32::getFileSizeImpl(const mstd::string& path) const {
#if defined(ZOCOS_FREESTANDING)
    WIN32_FILE_ATTRIBUTE_DATA info{};
    const auto wide = utf8ToWide(path);
    if (wide.empty() || !GetFileAttributesExW(wide.c_str(), GetFileExInfoStandard, &info) ||
        (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        return 0;
    return (static_cast<mstd::uintmax_t>(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
#else
    std::error_code ec;
    const std::filesystem::path fsPath = std::filesystem::u8path(path.c_str());
    const std::uintmax_t size = std::filesystem::file_size(fsPath, ec);
    if (ec) {
        return 0;
    }
    return static_cast<mstd::uintmax_t>(size);
#endif
}

mstd::string FileUtilsWin32::getWritablePathImpl() const {
    mstd::wstring tempPath(static_cast<mstd::size_t>(MAX_PATH), L'\0');
    DWORD count = GetTempPathW(static_cast<DWORD>(tempPath.size()), tempPath.data());
    if (count == 0) {
        return {};
    }

    if (count >= tempPath.size()) {
        tempPath.resize(static_cast<mstd::size_t>(count) + 1, L'\0');
        count = GetTempPathW(static_cast<DWORD>(tempPath.size()), tempPath.data());
        if (count == 0 || count >= tempPath.size()) {
            return {};
        }
    }

    tempPath.resize(count);

#if defined(ZOCOS_FREESTANDING)
    tempPath += L"zocos";
    auto path = wideToUtf8(tempPath.c_str());
    if (!createDirectoryImpl(path))
        return {};
    if (!path.empty() && path.back() != '/')
        path.push_back('/');
    return path;
#else
    std::error_code ec;
    std::filesystem::path writablePath = std::filesystem::path(tempPath.c_str()) / "zocos";
    std::filesystem::create_directories(writablePath, ec);
    if (ec) {
        return {};
    }

    const std::string generic = writablePath.lexically_normal().generic_string();
    mstd::string utf8Path(generic.c_str(), generic.size());
    if (!utf8Path.empty() && utf8Path.back() != '/') {
        utf8Path.push_back('/');
    }
    return utf8Path;
#endif
}

bool FileUtilsWin32::createDirectoryImpl(const mstd::string& dirPath) const {
    if (dirPath.empty()) {
        return false;
    }

#if defined(ZOCOS_FREESTANDING)
    const auto wide = utf8ToWide(dirPath);
    if (wide.empty())
        return false;
    if (CreateDirectoryW(wide.c_str(), nullptr))
        return true;
    if (GetLastError() == ERROR_ALREADY_EXISTS)
        return isDirectoryExistImpl(dirPath);
    if (GetLastError() != ERROR_PATH_NOT_FOUND)
        return false;
    const auto parent = parentPathImpl(dirPath);
    if (parent.empty() || parent == dirPath || !createDirectoryImpl(parent))
        return false;
    return CreateDirectoryW(wide.c_str(), nullptr) ||
           (GetLastError() == ERROR_ALREADY_EXISTS && isDirectoryExistImpl(dirPath));
#else
    std::error_code ec;
    const std::filesystem::path fsPath = std::filesystem::u8path(dirPath.c_str());
    if (std::filesystem::exists(fsPath, ec)) {
        return std::filesystem::is_directory(fsPath, ec) && !ec;
    }

    ec.clear();
    return std::filesystem::create_directories(fsPath, ec) && !ec;
#endif
}

bool FileUtilsWin32::removeDirectoryImpl(const mstd::string& dirPath) const {
    if (dirPath.empty()) {
        return false;
    }

#if defined(ZOCOS_FREESTANDING)
    const auto wide = utf8ToWide(normalizePathImpl(dirPath));
    return !wide.empty() && removeDirectoryTree(wide);
#else
    std::error_code ec;
    const std::filesystem::path fsPath = std::filesystem::u8path(dirPath.c_str());
    if (!std::filesystem::exists(fsPath, ec)) {
        return !ec;
    }

    if (!std::filesystem::is_directory(fsPath, ec) || ec) {
        return false;
    }

    const auto removedCount = std::filesystem::remove_all(fsPath, ec);
    return !ec && removedCount != static_cast<std::uintmax_t>(-1);
#endif
}

bool FileUtilsWin32::removeFileImpl(const mstd::string& path) const {
    if (path.empty()) {
        return false;
    }

#if defined(ZOCOS_FREESTANDING)
    const auto wide = utf8ToWide(path);
    if (wide.empty())
        return false;
    if (DeleteFileW(wide.c_str()))
        return true;
    return GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;
#else
    std::error_code ec;
    const std::filesystem::path fsPath = std::filesystem::u8path(path.c_str());
    if (!std::filesystem::exists(fsPath, ec)) {
        return !ec;
    }

    if (std::filesystem::is_directory(fsPath, ec) || ec) {
        return false;
    }

    const bool removed = std::filesystem::remove(fsPath, ec);
    return !ec && removed;
#endif
}

bool FileUtilsWin32::renameFileImpl(const mstd::string& oldPath, const mstd::string& newPath) const {
    const mstd::wstring oldWidePath = utf8ToWide(oldPath);
    const mstd::wstring newWidePath = utf8ToWide(newPath);
    if (oldWidePath.empty() || newWidePath.empty()) {
        return false;
    }

    return MoveFileExW(oldWidePath.c_str(), newWidePath.c_str(),
                       MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING)
           != 0;
}

mstd::string FileUtilsWin32::normalizePathImpl(const mstd::string& path) const {
    if (path.empty()) {
        return {};
    }

#if defined(ZOCOS_FREESTANDING)
    const auto wide = utf8ToWide(path);
    mstd::vector<wchar_t> normalized(32768, L'\0');
    if (wide.empty() || FAILED(PathCchCanonicalizeEx(normalized.data(), normalized.size(),
                                                    wide.c_str(), PATHCCH_ALLOW_LONG_PATHS)))
        return {};
    return wideToUtf8(normalized.data());
#else
    const std::filesystem::path fsPath = std::filesystem::u8path(path.c_str()).lexically_normal();
    const std::string generic = fsPath.generic_string();
    return mstd::string(generic.c_str(), generic.size());
#endif
}

mstd::string FileUtilsWin32::joinPathImpl(const mstd::string& directory,
                                         const mstd::string& filename) const {
    if (directory.empty()) {
        return normalizePathImpl(filename);
    }
    if (filename.empty()) {
        return normalizePathImpl(directory);
    }

#if defined(ZOCOS_FREESTANDING)
    const auto wideDirectory = utf8ToWide(directory);
    const auto wideFilename = utf8ToWide(filename);
    mstd::vector<wchar_t> joined(32768, L'\0');
    if (wideDirectory.empty() || wideFilename.empty() ||
        FAILED(PathCchCombineEx(joined.data(), joined.size(), wideDirectory.c_str(),
                               wideFilename.c_str(), PATHCCH_ALLOW_LONG_PATHS)))
        return {};
    return wideToUtf8(joined.data());
#else
    const std::filesystem::path joinedPath =
        (std::filesystem::u8path(directory.c_str()) / std::filesystem::u8path(filename.c_str()))
            .lexically_normal();
    const std::string generic = joinedPath.generic_string();
    return mstd::string(generic.c_str(), generic.size());
#endif
}

} // namespace zocos

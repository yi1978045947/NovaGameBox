#include "game/GameService.h"

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <map>
#include <set>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <sstream>
#include <vector>
#include <windows.h>

namespace
{
struct GameManifest
{
    std::string id;
    std::string name;
    std::string iconText;
    std::string iconUrl;
    std::string sizeText;
    std::string statusText;
    std::string downloadUrl;
    std::string storePage;
    std::string version;
    std::wstring launchStart;
    std::wstring launchClient;
    std::wstring launchLoginPath;
    std::wstring arguments;
    std::vector<std::wstring> requiredFiles;
    std::vector<std::wstring> optionalFiles;
    std::vector<std::wstring> folderHints;
    bool enabled = true;
    int sortIndex = 0;
};

struct LocalGame
{
    std::string id;
    std::wstring installPath;
    std::wstring startFile;
    std::wstring clientFile;
    std::string source;
    std::string detectedBy;
    std::string lastScannedAt;
    std::string lastPlayedAt;
    bool hidden = false;
};

constexpr const char* kInstalledStatusUtf8 =
    "\xE5\xB7\xB2\xE5\xAE\x89\xE8\xA3\x85 \xC2\xB7 \xE5\x8F\xAF\xE5\x90\xAF\xE5\x8A\xA8";
constexpr const char* kDownloadableStatusPrefixUtf8 =
    "\xE5\x8F\xAF\xE4\xB8\x8B\xE8\xBD\xBD \xC2\xB7 ";
constexpr const char* kNotInstalledStatusUtf8 =
    "\xE6\x9C\xAA\xE5\xAE\x89\xE8\xA3\x85";

std::wstring Utf8ToWide(const std::string& value)
{
    if (value.empty())
    {
        return L"";
    }

    const int size = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), nullptr, 0);
    if (size <= 0)
    {
        return L"";
    }

    std::wstring wide(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), &wide[0], size);
    return wide;
}

std::string WideToUtf8(const std::wstring& value)
{
    if (value.empty())
    {
        return "";
    }

    const int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0)
    {
        return "";
    }

    std::string utf8(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), &utf8[0], size, nullptr, nullptr);
    return utf8;
}

bool FileExists(const std::wstring& path)
{
    if (path.empty())
    {
        return false;
    }

    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool DirectoryExists(const std::wstring& path)
{
    if (path.empty())
    {
        return false;
    }

    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring JoinPath(const std::wstring& left, const std::wstring& right)
{
    if (left.empty())
    {
        return right;
    }

    if (right.empty())
    {
        return left;
    }

    if (left.back() == L'\\' || left.back() == L'/')
    {
        return left + right;
    }

    return left + L"\\" + right;
}

std::wstring ParentPath(const std::wstring& path)
{
    const size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos)
    {
        return L"";
    }

    return path.substr(0, slash);
}

std::wstring FileNameOf(const std::wstring& path)
{
    const size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos)
    {
        return path;
    }

    return path.substr(slash + 1);
}

std::wstring TrimTrailingSlash(std::wstring path)
{
    while (path.size() > 3 && (path.back() == L'\\' || path.back() == L'/'))
    {
        path.pop_back();
    }
    return path;
}

std::wstring ToLowerWide(std::wstring value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](wchar_t ch) {
        return static_cast<wchar_t>(std::towlower(ch));
    });
    return value;
}

bool EndsWithNoCase(const std::wstring& value, const std::wstring& suffix)
{
    if (suffix.size() > value.size())
    {
        return false;
    }

    const std::wstring lowerValue = ToLowerWide(value);
    const std::wstring lowerSuffix = ToLowerWide(suffix);
    return lowerValue.compare(lowerValue.size() - lowerSuffix.size(), lowerSuffix.size(), lowerSuffix) == 0;
}

std::wstring GetModuleDirectory()
{
    wchar_t path[MAX_PATH] = {0};
    const DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH)
    {
        return L"";
    }

    return ParentPath(path);
}

std::wstring GetAppDataDirectory()
{
    wchar_t appData[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, appData)))
    {
        return L"";
    }

    const std::wstring novaDir = JoinPath(appData, L"NovaGameBox");
    CreateDirectoryW(novaDir.c_str(), nullptr);
    return novaDir;
}

std::wstring GetKnownFolderPath(int csidl)
{
    wchar_t path[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathW(nullptr, csidl, nullptr, SHGFP_TYPE_CURRENT, path)))
    {
        return L"";
    }
    return path;
}

std::string ReadTextFile(const std::wstring& path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
    {
        return "";
    }

    std::ostringstream buffer;
    buffer << stream.rdbuf();
    std::string data = buffer.str();
    if (data.size() >= 3 &&
        static_cast<unsigned char>(data[0]) == 0xEF &&
        static_cast<unsigned char>(data[1]) == 0xBB &&
        static_cast<unsigned char>(data[2]) == 0xBF)
    {
        data.erase(0, 3);
    }
    return data;
}

bool WriteTextFile(const std::wstring& path, const std::string& data)
{
    const std::wstring parent = ParentPath(path);
    if (!parent.empty())
    {
        CreateDirectoryW(parent.c_str(), nullptr);
    }

    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
    {
        return false;
    }

    stream.write(data.data(), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(stream);
}

void SkipWhitespace(const std::string& text, size_t& pos)
{
    while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\n' || text[pos] == '\r' || text[pos] == '\t'))
    {
        ++pos;
    }
}

std::string JsonEscape(const std::string& value)
{
    std::string escaped;
    escaped.reserve(value.size() + 8);
    for (char ch : value)
    {
        switch (ch)
        {
        case '\\':
            escaped += "\\\\";
            break;
        case '"':
            escaped += "\\\"";
            break;
        case '\b':
            escaped += "\\b";
            break;
        case '\f':
            escaped += "\\f";
            break;
        case '\n':
            escaped += "\\n";
            break;
        case '\r':
            escaped += "\\r";
            break;
        case '\t':
            escaped += "\\t";
            break;
        default:
            escaped.push_back(ch);
            break;
        }
    }
    return escaped;
}

std::string JsonStringValue(const std::string& value)
{
    return "\"" + JsonEscape(value) + "\"";
}

std::string ParseJsonStringAt(const std::string& text, size_t& pos)
{
    std::string result;
    if (pos >= text.size() || text[pos] != '"')
    {
        return result;
    }

    ++pos;
    while (pos < text.size())
    {
        const char ch = text[pos++];
        if (ch == '"')
        {
            break;
        }

        if (ch != '\\' || pos >= text.size())
        {
            result.push_back(ch);
            continue;
        }

        const char escaped = text[pos++];
        switch (escaped)
        {
        case '"':
        case '\\':
        case '/':
            result.push_back(escaped);
            break;
        case 'b':
            result.push_back('\b');
            break;
        case 'f':
            result.push_back('\f');
            break;
        case 'n':
            result.push_back('\n');
            break;
        case 'r':
            result.push_back('\r');
            break;
        case 't':
            result.push_back('\t');
            break;
        default:
            result.push_back(escaped);
            break;
        }
    }
    return result;
}

size_t FindJsonKey(const std::string& object, const std::string& key)
{
    const std::string needle = "\"" + key + "\"";
    size_t pos = 0;
    while ((pos = object.find(needle, pos)) != std::string::npos)
    {
        const size_t before = pos == 0 ? 0 : pos - 1;
        const size_t after = pos + needle.size();
        if ((pos == 0 || object[before] != '\\') && after < object.size())
        {
            size_t colon = after;
            SkipWhitespace(object, colon);
            if (colon < object.size() && object[colon] == ':')
            {
                return colon + 1;
            }
        }
        pos = after;
    }
    return std::string::npos;
}

std::string JsonStringField(const std::string& object, const std::string& key)
{
    size_t pos = FindJsonKey(object, key);
    if (pos == std::string::npos)
    {
        return "";
    }

    SkipWhitespace(object, pos);
    return ParseJsonStringAt(object, pos);
}

bool JsonBoolField(const std::string& object, const std::string& key, bool fallback)
{
    size_t pos = FindJsonKey(object, key);
    if (pos == std::string::npos)
    {
        return fallback;
    }

    SkipWhitespace(object, pos);
    if (object.compare(pos, 4, "true") == 0)
    {
        return true;
    }
    if (object.compare(pos, 5, "false") == 0)
    {
        return false;
    }
    return fallback;
}

int JsonIntField(const std::string& object, const std::string& key, int fallback)
{
    size_t pos = FindJsonKey(object, key);
    if (pos == std::string::npos)
    {
        return fallback;
    }

    SkipWhitespace(object, pos);
    int sign = 1;
    if (pos < object.size() && object[pos] == '-')
    {
        sign = -1;
        ++pos;
    }

    int value = 0;
    bool hasDigit = false;
    while (pos < object.size() && object[pos] >= '0' && object[pos] <= '9')
    {
        value = value * 10 + (object[pos] - '0');
        hasDigit = true;
        ++pos;
    }
    return hasDigit ? value * sign : fallback;
}

std::string ExtractJsonArrayText(const std::string& object, const std::string& key)
{
    size_t pos = FindJsonKey(object, key);
    if (pos == std::string::npos)
    {
        return "";
    }

    SkipWhitespace(object, pos);
    if (pos >= object.size() || object[pos] != '[')
    {
        return "";
    }

    size_t start = pos;
    int depth = 0;
    bool inString = false;
    bool escaping = false;
    for (; pos < object.size(); ++pos)
    {
        const char ch = object[pos];
        if (inString)
        {
            if (escaping)
            {
                escaping = false;
            }
            else if (ch == '\\')
            {
                escaping = true;
            }
            else if (ch == '"')
            {
                inString = false;
            }
            continue;
        }

        if (ch == '"')
        {
            inString = true;
        }
        else if (ch == '[')
        {
            ++depth;
        }
        else if (ch == ']')
        {
            --depth;
            if (depth == 0)
            {
                return object.substr(start, pos - start + 1);
            }
        }
    }

    return "";
}

std::vector<std::string> JsonStringArrayField(const std::string& object, const std::string& key)
{
    std::vector<std::string> values;
    const std::string arrayText = ExtractJsonArrayText(object, key);
    if (arrayText.empty())
    {
        return values;
    }

    size_t pos = 1;
    while (pos < arrayText.size())
    {
        SkipWhitespace(arrayText, pos);
        if (pos >= arrayText.size() || arrayText[pos] == ']')
        {
            break;
        }

        if (arrayText[pos] == '"')
        {
            values.push_back(ParseJsonStringAt(arrayText, pos));
        }
        else
        {
            ++pos;
        }
    }
    return values;
}

std::vector<std::string> JsonObjectArrayField(const std::string& object, const std::string& key)
{
    std::vector<std::string> objects;
    const std::string arrayText = ExtractJsonArrayText(object, key);
    if (arrayText.empty())
    {
        return objects;
    }

    bool inString = false;
    bool escaping = false;
    int depth = 0;
    size_t objectStart = std::string::npos;

    for (size_t pos = 1; pos + 1 < arrayText.size(); ++pos)
    {
        const char ch = arrayText[pos];
        if (inString)
        {
            if (escaping)
            {
                escaping = false;
            }
            else if (ch == '\\')
            {
                escaping = true;
            }
            else if (ch == '"')
            {
                inString = false;
            }
            continue;
        }

        if (ch == '"')
        {
            inString = true;
        }
        else if (ch == '{')
        {
            if (depth == 0)
            {
                objectStart = pos;
            }
            ++depth;
        }
        else if (ch == '}')
        {
            --depth;
            if (depth == 0 && objectStart != std::string::npos)
            {
                objects.push_back(arrayText.substr(objectStart, pos - objectStart + 1));
                objectStart = std::string::npos;
            }
        }
    }

    return objects;
}

std::vector<std::wstring> ToWideArray(const std::vector<std::string>& values)
{
    std::vector<std::wstring> wide;
    wide.reserve(values.size());
    for (const std::string& value : values)
    {
        const std::wstring converted = Utf8ToWide(value);
        if (!converted.empty())
        {
            wide.push_back(converted);
        }
    }
    return wide;
}

std::string CurrentIsoTime()
{
    SYSTEMTIME time;
    GetLocalTime(&time);
    char buffer[64] = {0};
    sprintf_s(buffer,
              "%04u-%02u-%02uT%02u:%02u:%02u",
              time.wYear,
              time.wMonth,
              time.wDay,
              time.wHour,
              time.wMinute,
              time.wSecond);
    return buffer;
}

std::wstring ManifestPath()
{
    return JoinPath(GetModuleDirectory(), L"frontend\\app\\data\\games.json");
}

std::wstring LibraryPath()
{
    return JoinPath(GetAppDataDirectory(), L"library.json");
}

std::vector<GameManifest> LoadManifest()
{
    std::vector<GameManifest> games;
    const std::string data = ReadTextFile(ManifestPath());
    if (data.empty())
    {
        return games;
    }

    for (const std::string& object : JsonObjectArrayField(data, "games"))
    {
        GameManifest game;
        game.id = JsonStringField(object, "id");
        game.name = JsonStringField(object, "name");
        game.iconText = JsonStringField(object, "iconText");
        game.iconUrl = JsonStringField(object, "icon");
        game.sizeText = JsonStringField(object, "sizeText");
        game.downloadUrl = JsonStringField(object, "downloadUrl");
        game.storePage = JsonStringField(object, "storePage");
        game.version = JsonStringField(object, "version");
        game.launchStart = Utf8ToWide(JsonStringField(object, "start"));
        game.launchClient = Utf8ToWide(JsonStringField(object, "client"));
        game.launchLoginPath = Utf8ToWide(JsonStringField(object, "loginPath"));
        game.arguments = Utf8ToWide(JsonStringField(object, "arguments"));
        game.requiredFiles = ToWideArray(JsonStringArrayField(object, "requiredFiles"));
        game.optionalFiles = ToWideArray(JsonStringArrayField(object, "optionalFiles"));
        game.folderHints = ToWideArray(JsonStringArrayField(object, "folderHints"));
        game.enabled = JsonBoolField(object, "enabled", true);
        game.sortIndex = JsonIntField(object, "sortIndex", 0);

        if (game.id.empty() || game.name.empty() || game.launchStart.empty() || game.requiredFiles.empty() || !game.enabled)
        {
            continue;
        }

        if (game.iconText.empty())
        {
            game.iconText = game.name.substr(0, 1);
        }
        game.statusText = kNotInstalledStatusUtf8;
        games.push_back(game);
    }

    std::sort(games.begin(), games.end(), [](const GameManifest& left, const GameManifest& right) {
        if (left.sortIndex == right.sortIndex)
        {
            return left.id < right.id;
        }
        return left.sortIndex < right.sortIndex;
    });
    return games;
}

std::vector<LocalGame> LoadLibrary()
{
    std::vector<LocalGame> games;
    const std::string data = ReadTextFile(LibraryPath());
    if (data.empty())
    {
        return games;
    }

    for (const std::string& object : JsonObjectArrayField(data, "games"))
    {
        LocalGame game;
        game.id = JsonStringField(object, "id");
        game.installPath = Utf8ToWide(JsonStringField(object, "installPath"));
        game.startFile = Utf8ToWide(JsonStringField(object, "startFile"));
        game.clientFile = Utf8ToWide(JsonStringField(object, "clientFile"));
        game.source = JsonStringField(object, "source");
        game.detectedBy = JsonStringField(object, "detectedBy");
        game.lastScannedAt = JsonStringField(object, "lastScannedAt");
        game.lastPlayedAt = JsonStringField(object, "lastPlayedAt");
        game.hidden = JsonBoolField(object, "hidden", false);

        if (!game.id.empty() && !game.startFile.empty())
        {
            games.push_back(game);
        }
    }
    return games;
}

void SaveLibrary(const std::vector<LocalGame>& games)
{
    std::string json = "{\n  \"schemaVersion\": 1,\n  \"games\": [\n";
    bool first = true;
    for (const LocalGame& game : games)
    {
        if (game.id.empty())
        {
            continue;
        }

        if (!first)
        {
            json += ",\n";
        }
        first = false;
        json += "    {\n";
        json += "      \"id\": " + JsonStringValue(game.id) + ",\n";
        json += "      \"installPath\": " + JsonStringValue(WideToUtf8(game.installPath)) + ",\n";
        json += "      \"startFile\": " + JsonStringValue(WideToUtf8(game.startFile)) + ",\n";
        json += "      \"clientFile\": " + JsonStringValue(WideToUtf8(game.clientFile)) + ",\n";
        json += "      \"installed\": true,\n";
        json += std::string("      \"hidden\": ") + (game.hidden ? "true" : "false") + ",\n";
        json += "      \"source\": " + JsonStringValue(game.source.empty() ? "scan" : game.source) + ",\n";
        json += "      \"detectedBy\": " + JsonStringValue(game.detectedBy.empty() ? "requiredFiles" : game.detectedBy) + ",\n";
        json += "      \"lastScannedAt\": " + JsonStringValue(game.lastScannedAt) + ",\n";
        json += "      \"lastPlayedAt\": " + JsonStringValue(game.lastPlayedAt) + "\n";
        json += "    }";
    }
    json += "\n  ]\n}\n";
    WriteTextFile(LibraryPath(), json);
}

const GameManifest* FindManifest(const std::vector<GameManifest>& manifest, const std::string& id)
{
    for (const GameManifest& game : manifest)
    {
        if (game.id == id)
        {
            return &game;
        }
    }
    return nullptr;
}

LocalGame* FindLocalGame(std::vector<LocalGame>& games, const std::string& id)
{
    for (LocalGame& game : games)
    {
        if (game.id == id)
        {
            return &game;
        }
    }
    return nullptr;
}

const LocalGame* FindLocalGame(const std::vector<LocalGame>& games, const std::string& id)
{
    for (const LocalGame& game : games)
    {
        if (game.id == id)
        {
            return &game;
        }
    }
    return nullptr;
}

bool ResolveShortcut(const std::wstring& path, std::wstring& target, std::wstring& workingDir)
{
    if (!EndsWithNoCase(path, L".lnk"))
    {
        return false;
    }

    IShellLinkW* shellLink = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&shellLink));
    if (FAILED(hr) || shellLink == nullptr)
    {
        return false;
    }

    IPersistFile* persistFile = nullptr;
    hr = shellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&persistFile));
    if (FAILED(hr) || persistFile == nullptr)
    {
        shellLink->Release();
        return false;
    }

    bool ok = false;
    if (SUCCEEDED(persistFile->Load(path.c_str(), STGM_READ)))
    {
        wchar_t targetBuffer[MAX_PATH] = {0};
        wchar_t workingBuffer[MAX_PATH] = {0};
        if (SUCCEEDED(shellLink->GetPath(targetBuffer, MAX_PATH, nullptr, SLGP_UNCPRIORITY)) && targetBuffer[0] != L'\0')
        {
            target = targetBuffer;
            if (SUCCEEDED(shellLink->GetWorkingDirectory(workingBuffer, MAX_PATH)) && workingBuffer[0] != L'\0')
            {
                workingDir = workingBuffer;
            }
            ok = true;
        }
    }

    persistFile->Release();
    shellLink->Release();
    return ok;
}

void AddCandidate(std::vector<std::wstring>& candidates, std::set<std::wstring>& seen, const std::wstring& value)
{
    std::wstring path = TrimTrailingSlash(value);
    if (path.empty())
    {
        return;
    }

    std::wstring target;
    std::wstring workingDir;
    if (ResolveShortcut(path, target, workingDir))
    {
        if (DirectoryExists(workingDir))
        {
            AddCandidate(candidates, seen, workingDir);
        }
        if (FileExists(target))
        {
            AddCandidate(candidates, seen, ParentPath(target));
        }
        return;
    }

    if (FileExists(path))
    {
        path = ParentPath(path);
    }

    if (!DirectoryExists(path))
    {
        return;
    }

    const std::wstring key = ToLowerWide(path);
    if (seen.insert(key).second)
    {
        candidates.push_back(path);
    }
}

void EnumFilesDepth(const std::wstring& root, int depth, std::vector<std::wstring>& files)
{
    if (root.empty() || depth < 0)
    {
        return;
    }

    const std::wstring pattern = JoinPath(root, L"*");
    WIN32_FIND_DATAW findData;
    HANDLE handle = FindFirstFileW(pattern.c_str(), &findData);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return;
    }

    do
    {
        if (wcscmp(findData.cFileName, L".") == 0 || wcscmp(findData.cFileName, L"..") == 0)
        {
            continue;
        }

        const std::wstring child = JoinPath(root, findData.cFileName);
        if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            if (depth > 0)
            {
                EnumFilesDepth(child, depth - 1, files);
            }
        }
        else
        {
            files.push_back(child);
        }
    } while (FindNextFileW(handle, &findData));

    FindClose(handle);
}

void AddShortcutCandidates(std::vector<std::wstring>& candidates, std::set<std::wstring>& seen)
{
    std::vector<std::wstring> roots;
    roots.push_back(GetKnownFolderPath(CSIDL_DESKTOPDIRECTORY));
    roots.push_back(GetKnownFolderPath(CSIDL_STARTMENU));
    roots.push_back(GetKnownFolderPath(CSIDL_COMMON_STARTMENU));
    roots.push_back(L"C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs");

    for (const std::wstring& root : roots)
    {
        std::vector<std::wstring> files;
        EnumFilesDepth(root, 2, files);
        for (const std::wstring& file : files)
        {
            if (EndsWithNoCase(file, L".lnk") || EndsWithNoCase(file, L".exe"))
            {
                AddCandidate(candidates, seen, file);
            }
        }
    }
}

void AddRegistryCandidates(const std::vector<GameManifest>& manifest, std::vector<std::wstring>& candidates, std::set<std::wstring>& seen)
{
    (void)manifest;
    const wchar_t* keys[] = {
        L"Software\\SNDA",
        L"Software\\WOW6432Node\\SNDA",
        L"Software\\shandagames",
        L"Software\\WOW6432Node\\shandagames"};

    for (const wchar_t* key : keys)
    {
        HKEY handle = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &handle) != ERROR_SUCCESS)
        {
            continue;
        }

        wchar_t value[MAX_PATH * 2] = {0};
        DWORD type = REG_SZ;
        DWORD size = sizeof(value);
        if (RegQueryValueExW(handle, L"path", nullptr, &type, reinterpret_cast<LPBYTE>(value), &size) == ERROR_SUCCESS)
        {
            AddCandidate(candidates, seen, value);
        }
        RegCloseKey(handle);
    }
}

void AddCommonHintCandidates(const std::vector<GameManifest>& manifest, std::vector<std::wstring>& candidates, std::set<std::wstring>& seen)
{
    std::vector<std::wstring> baseRoots;
    DWORD driveMask = GetLogicalDrives();
    for (wchar_t drive = L'C'; drive <= L'Z'; ++drive)
    {
        if ((driveMask & (1 << (drive - L'A'))) == 0)
        {
            continue;
        }
        std::wstring root;
        root.push_back(drive);
        root += L":\\";
        baseRoots.push_back(root);
        baseRoots.push_back(JoinPath(root, L"Games"));
        baseRoots.push_back(JoinPath(root, L"Downloads"));
        baseRoots.push_back(JoinPath(root, L"Download"));
        baseRoots.push_back(JoinPath(root, L"feishudownload"));
        baseRoots.push_back(JoinPath(root, L"盛大游戏"));
        baseRoots.push_back(JoinPath(root, L"SDO"));
        baseRoots.push_back(JoinPath(root, L"下载"));
    }

    baseRoots.push_back(GetKnownFolderPath(CSIDL_PROGRAM_FILES));
    baseRoots.push_back(GetKnownFolderPath(CSIDL_PROGRAM_FILESX86));

    for (const GameManifest& game : manifest)
    {
        std::vector<std::wstring> hints = game.folderHints;
        hints.push_back(Utf8ToWide(game.name));
        hints.push_back(Utf8ToWide(game.id));

        for (const std::wstring& root : baseRoots)
        {
            if (!DirectoryExists(root))
            {
                continue;
            }
            for (const std::wstring& hint : hints)
            {
                AddCandidate(candidates, seen, JoinPath(root, hint));
            }
        }
    }
}

std::vector<std::wstring> JsonWideArrayField(const std::string& object, const std::string& key)
{
    return ToWideArray(JsonStringArrayField(object, key));
}

void AddRequestCandidates(const std::string& paramJson, std::vector<std::wstring>& candidates, std::set<std::wstring>& seen)
{
    for (const std::string& key : {"path", "root", "installPath"})
    {
        const std::string value = JsonStringField(paramJson, key);
        if (!value.empty())
        {
            AddCandidate(candidates, seen, Utf8ToWide(value));
        }
    }

    for (const std::wstring& root : JsonWideArrayField(paramJson, "roots"))
    {
        AddCandidate(candidates, seen, root);
    }
}

std::wstring ChooseInstallDirectory()
{
    BROWSEINFOW browse = {};
    browse.hwndOwner = GetForegroundWindow();
    browse.lpszTitle = L"请选择游戏安装目录";
    browse.ulFlags = BIF_RETURNONLYFSDIRS | BIF_USENEWUI;

    LPITEMIDLIST item = SHBrowseForFolderW(&browse);
    if (item == nullptr)
    {
        return L"";
    }

    wchar_t path[MAX_PATH] = {0};
    const BOOL ok = SHGetPathFromIDListW(item, path);
    CoTaskMemFree(item);
    return ok ? TrimTrailingSlash(path) : L"";
}

void AddManualCandidates(const std::wstring& selectedPath, std::vector<std::wstring>& candidates, std::set<std::wstring>& seen)
{
    AddCandidate(candidates, seen, selectedPath);

    if (!DirectoryExists(selectedPath))
    {
        return;
    }

    std::vector<std::wstring> files;
    EnumFilesDepth(selectedPath, 1, files);
    for (const std::wstring& file : files)
    {
        if (EndsWithNoCase(file, L".exe") || EndsWithNoCase(file, L".lnk") || EndsWithNoCase(file, L".dll"))
        {
            AddCandidate(candidates, seen, file);
        }
    }
}

bool MatchGameDirectory(const std::wstring& candidate, const GameManifest& game)
{
    for (const std::wstring& required : game.requiredFiles)
    {
        if (!FileExists(JoinPath(candidate, required)))
        {
            return false;
        }
    }
    return true;
}

LocalGame BuildLocalGame(const GameManifest& manifest, const std::wstring& installPath, const std::string& source)
{
    LocalGame game;
    game.id = manifest.id;
    game.installPath = TrimTrailingSlash(installPath);
    game.startFile = JoinPath(game.installPath, manifest.launchStart);
    game.clientFile = manifest.launchClient.empty() ? game.startFile : JoinPath(game.installPath, manifest.launchClient);
    game.source = source;
    game.detectedBy = "requiredFiles";
    game.lastScannedAt = CurrentIsoTime();
    return game;
}

bool IsUninstallerName(const std::wstring& fileName)
{
    const std::wstring lower = ToLowerWide(fileName);
    if (lower == L"uninstall.exe" || lower == L"uninst.exe" || lower == L"uninstaller.exe")
    {
        return true;
    }

    return lower.size() > 4 &&
        lower.rfind(L"unins", 0) == 0 &&
        EndsWithNoCase(lower, L".exe");
}

std::wstring FindUninstaller(const LocalGame& game)
{
    if (!DirectoryExists(game.installPath))
    {
        return L"";
    }

    const std::wstring directCandidates[] = {
        L"uninstall.exe",
        L"uninst.exe",
        L"unins000.exe",
        L"unins001.exe",
        L"uninstaller.exe"};

    for (const std::wstring& candidate : directCandidates)
    {
        const std::wstring path = JoinPath(game.installPath, candidate);
        if (FileExists(path))
        {
            return path;
        }
    }

    std::vector<std::wstring> files;
    EnumFilesDepth(game.installPath, 1, files);
    for (const std::wstring& file : files)
    {
        if (IsUninstallerName(FileNameOf(file)))
        {
            return file;
        }
    }

    return L"";
}

void MergeLocalGame(std::vector<LocalGame>& library, const LocalGame& detected)
{
    LocalGame* existing = FindLocalGame(library, detected.id);
    if (existing == nullptr)
    {
        library.push_back(detected);
        return;
    }

    existing->installPath = detected.installPath;
    existing->startFile = detected.startFile;
    existing->clientFile = detected.clientFile;
    existing->source = detected.source;
    existing->detectedBy = detected.detectedBy;
    existing->lastScannedAt = detected.lastScannedAt;
}

std::vector<LocalGame> ScanForGames(const std::vector<GameManifest>& manifest, const std::string& paramJson)
{
    std::vector<std::wstring> candidates;
    std::set<std::wstring> seenCandidates;

    AddRequestCandidates(paramJson, candidates, seenCandidates);

    for (const LocalGame& game : LoadLibrary())
    {
        AddCandidate(candidates, seenCandidates, game.installPath);
        AddCandidate(candidates, seenCandidates, game.startFile);
    }

    AddShortcutCandidates(candidates, seenCandidates);
    AddRegistryCandidates(manifest, candidates, seenCandidates);
    AddCommonHintCandidates(manifest, candidates, seenCandidates);

    std::vector<LocalGame> detected;
    std::set<std::string> seenGames;
    for (const std::wstring& candidate : candidates)
    {
        for (const GameManifest& game : manifest)
        {
            if (seenGames.find(game.id) != seenGames.end())
            {
                continue;
            }

            if (MatchGameDirectory(candidate, game))
            {
                detected.push_back(BuildLocalGame(game, candidate, "scan"));
                seenGames.insert(game.id);
            }
        }
    }
    return detected;
}

std::string GameToJson(const GameManifest& manifest, const LocalGame* local)
{
    const bool installed = local != nullptr && FileExists(local->startFile);
    const std::string status = installed
        ? kInstalledStatusUtf8
        : (!manifest.sizeText.empty() ? std::string(kDownloadableStatusPrefixUtf8) + manifest.sizeText : kNotInstalledStatusUtf8);

    std::string json = "{";
    json += "\"id\":" + JsonStringValue(manifest.id);
    json += ",\"name\":" + JsonStringValue(manifest.name);
    json += ",\"icon\":" + JsonStringValue(manifest.iconText);
    json += ",\"iconUrl\":" + JsonStringValue(manifest.iconUrl);
    json += ",\"sizeText\":" + JsonStringValue(manifest.sizeText);
    json += ",\"status\":" + JsonStringValue(status);
    json += ",\"installed\":" + std::string(installed ? "true" : "false");
    json += ",\"downloadUrl\":" + JsonStringValue(manifest.downloadUrl);
    json += ",\"storePage\":" + JsonStringValue(manifest.storePage);
    if (local != nullptr)
    {
        json += ",\"installPath\":" + JsonStringValue(WideToUtf8(local->installPath));
        json += ",\"startFile\":" + JsonStringValue(WideToUtf8(local->startFile));
        json += ",\"lastPlayedAt\":" + JsonStringValue(local->lastPlayedAt);
    }
    json += "}";
    return json;
}

std::string GamesResponseJson(const std::vector<GameManifest>& manifest, const std::vector<LocalGame>& library, bool installedOnly, const std::string& source)
{
    std::string json = "{\"games\":[";
    bool first = true;
    for (const GameManifest& game : manifest)
    {
        const LocalGame* local = FindLocalGame(library, game.id);
        if (installedOnly && (local == nullptr || !FileExists(local->startFile) || local->hidden))
        {
            continue;
        }

        if (!first)
        {
            json += ",";
        }
        first = false;
        json += GameToJson(game, local);
    }
    json += "],\"source\":" + JsonStringValue(source) + "}";
    return json;
}

std::string RequestedGameId(const std::string& paramJson)
{
    std::string id = JsonStringField(paramJson, "id");
    if (id.empty())
    {
        id = JsonStringField(paramJson, "gameId");
    }
    return id;
}
}

NativeResponse GameService::ScanInstalledGames(const std::string& paramJson)
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    const std::vector<GameManifest> manifest = LoadManifest();
    if (manifest.empty())
    {
        return NativeResponse::Error("game manifest not found");
    }

    std::vector<LocalGame> library = LoadLibrary();
    const std::vector<LocalGame> detected = ScanForGames(manifest, paramJson);
    for (const LocalGame& game : detected)
    {
        MergeLocalGame(library, game);
    }
    SaveLibrary(library);

    return NativeResponse::Ok(GamesResponseJson(manifest, library, true, "local-scan"));
}

NativeResponse GameService::ListInstalledGames(const std::string& paramJson)
{
    (void)paramJson;
    const std::vector<GameManifest> manifest = LoadManifest();
    if (manifest.empty())
    {
        return NativeResponse::Error("game manifest not found");
    }

    const std::vector<LocalGame> library = LoadLibrary();
    return NativeResponse::Ok(GamesResponseJson(manifest, library, true, "local-library"));
}

NativeResponse GameService::AddLocalGame(const std::string& paramJson)
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    const std::vector<GameManifest> manifest = LoadManifest();
    if (manifest.empty())
    {
        return NativeResponse::Error("game manifest not found");
    }

    std::wstring selectedPath = Utf8ToWide(JsonStringField(paramJson, "path"));
    if (selectedPath.empty())
    {
        selectedPath = ChooseInstallDirectory();
    }

    if (selectedPath.empty())
    {
        return NativeResponse::Ok("{\"games\":[],\"cancelled\":true,\"source\":\"manual-add\"}");
    }

    std::vector<std::wstring> candidates;
    std::set<std::wstring> seenCandidates;
    AddManualCandidates(selectedPath, candidates, seenCandidates);

    std::vector<LocalGame> detected;
    std::set<std::string> seenGames;
    for (const std::wstring& candidate : candidates)
    {
        for (const GameManifest& game : manifest)
        {
            if (seenGames.find(game.id) != seenGames.end())
            {
                continue;
            }

            if (MatchGameDirectory(candidate, game))
            {
                detected.push_back(BuildLocalGame(game, candidate, "manual-add"));
                seenGames.insert(game.id);
            }
        }
    }

    std::vector<LocalGame> library = LoadLibrary();
    for (const LocalGame& game : detected)
    {
        MergeLocalGame(library, game);
    }
    SaveLibrary(library);

    return NativeResponse::Ok(GamesResponseJson(manifest, library, true, "manual-add"));
}

NativeResponse GameService::LaunchGame(const std::string& paramJson)
{
    const std::string id = RequestedGameId(paramJson);
    if (id.empty())
    {
        return NativeResponse::Error("missing game id");
    }

    const std::vector<GameManifest> manifest = LoadManifest();
    if (FindManifest(manifest, id) == nullptr)
    {
        return NativeResponse::Error("unknown game id");
    }

    std::vector<LocalGame> library = LoadLibrary();
    LocalGame* local = FindLocalGame(library, id);
    if (local == nullptr || !FileExists(local->startFile))
    {
        return NativeResponse::Ok("{\"launched\":false,\"reason\":\"game not installed\"}");
    }

    const std::wstring workDir = DirectoryExists(local->installPath) ? local->installPath : ParentPath(local->startFile);
    HINSTANCE result = ShellExecuteW(nullptr, L"open", local->startFile.c_str(), nullptr, workDir.c_str(), SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) <= 32)
    {
        return NativeResponse::Error("failed to launch game");
    }

    local->lastPlayedAt = CurrentIsoTime();
    SaveLibrary(library);

    return NativeResponse::Ok("{\"launched\":true,\"gameId\":" + JsonStringValue(id) + "}");
}

NativeResponse GameService::OpenInstallDirectory(const std::string& paramJson)
{
    const std::string id = RequestedGameId(paramJson);
    if (id.empty())
    {
        return NativeResponse::Error("missing game id");
    }

    const std::vector<LocalGame> library = LoadLibrary();
    const LocalGame* local = FindLocalGame(library, id);
    if (local == nullptr || !DirectoryExists(local->installPath))
    {
        return NativeResponse::Error("install directory not found");
    }

    HINSTANCE result = ShellExecuteW(nullptr, L"open", local->installPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) <= 32)
    {
        return NativeResponse::Error("failed to open install directory");
    }

    return NativeResponse::Ok("{\"opened\":true,\"gameId\":" + JsonStringValue(id) + ",\"installPath\":" + JsonStringValue(WideToUtf8(local->installPath)) + "}");
}

NativeResponse GameService::UninstallGame(const std::string& paramJson)
{
    const std::string id = RequestedGameId(paramJson);
    if (id.empty())
    {
        return NativeResponse::Error("missing game id");
    }

    const std::vector<LocalGame> library = LoadLibrary();
    const LocalGame* local = FindLocalGame(library, id);
    if (local == nullptr || !DirectoryExists(local->installPath))
    {
        return NativeResponse::Error("install directory not found");
    }

    const std::wstring uninstaller = FindUninstaller(*local);
    if (uninstaller.empty())
    {
        return NativeResponse::Error("uninstaller not found");
    }

    const std::wstring workDir = ParentPath(uninstaller);
    HINSTANCE result = ShellExecuteW(nullptr, L"open", uninstaller.c_str(), nullptr, workDir.c_str(), SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) <= 32)
    {
        return NativeResponse::Error("failed to start uninstaller");
    }

    return NativeResponse::Ok("{\"accepted\":true,\"gameId\":" + JsonStringValue(id) + ",\"uninstaller\":" + JsonStringValue(WideToUtf8(uninstaller)) + "}");
}

NativeResponse GameService::RemoveLocalGame(const std::string& paramJson)
{
    const std::string id = RequestedGameId(paramJson);
    if (id.empty())
    {
        return NativeResponse::Error("missing game id");
    }

    const std::vector<GameManifest> manifest = LoadManifest();
    std::vector<LocalGame> library = LoadLibrary();
    LocalGame* local = FindLocalGame(library, id);
    if (local != nullptr)
    {
        local->hidden = true;
        SaveLibrary(library);
    }

    return NativeResponse::Ok(GamesResponseJson(manifest, library, true, "local-remove"));
}

NativeResponse GameService::RepairGame(const std::string& paramJson)
{
    const std::string id = RequestedGameId(paramJson);
    if (id.empty())
    {
        return NativeResponse::Error("missing game id");
    }

    return NativeResponse::Ok("{\"accepted\":true,\"gameId\":" + JsonStringValue(id) + ",\"state\":\"queued\"}");
}

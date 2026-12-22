// Copyright (c) 2013 The Chromium Embedded Framework Authors. All rights
// reserved. Use of this source code is governed by a BSD-style license that
// can be found in the LICENSE file.

#include "tests/cefsimple/ad_blocker.h"
#include "tests/cefsimple/simple_handler.h"
#include <algorithm>
#include <charconv>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <iomanip>

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "include/base/cef_callback.h"
#include "include/cef_app.h"
#include "include/cef_cookie.h"
#include "include/cef_parser.h"
#include "include/cef_values.h"
#include "include/cef_version.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_window.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "tests/cefsimple/chile_server.h"
#include "tests/cefsimple/tab_manager.h"

namespace
{
  const std::string kChileUiDirectory =
      "C:/Users/Penn/Desktop/Chile/chile_ui/";

  struct InternalPage
  {
    std::string name;
    std::string path;
    std::string file_path;
  };

  std::string NormalizeInternalName(const std::string &name)
  {
    std::string normalized;
    for (unsigned char character : name)
    {
      if (std::isalnum(character))
      {
        normalized += static_cast<char>(std::tolower(character));
      }
    }
    return normalized;
  }

  std::vector<InternalPage> LoadInternalPages()
  {
    std::ifstream file(kChileUiDirectory + "json/internals.json", std::ios::binary);
    if (!file)
    {
      OutputDebugStringA("Chile could not open chile_ui/json/internals.json\n");
      return {};
    }

    std::string json((std::istreambuf_iterator<char>(file)),
                     std::istreambuf_iterator<char>());
    CefRefPtr<CefValue> value = CefParseJSON(json, JSON_PARSER_RFC);
    if (!value || value->GetType() != VTYPE_LIST)
    {
      OutputDebugStringA("Chile could not parse chile_ui/json/internals.json\n");
      return {};
    }

    std::vector<InternalPage> pages;
    CefRefPtr<CefListValue> list = value->GetList();
    for (size_t index = 0; index < list->GetSize(); ++index)
    {
      CefRefPtr<CefDictionaryValue> page = list->GetDictionary(index);
      if (!page || page->GetType("name") != VTYPE_STRING ||
          page->GetType("path") != VTYPE_STRING ||
          page->GetType("file_path") != VTYPE_STRING)
      {
        continue;
      }

      InternalPage entry{
          page->GetString("name").ToString(),
          page->GetString("path").ToString(),
          page->GetString("file_path").ToString()};
      if (NormalizeInternalName(entry.name).empty() ||
          entry.path.rfind("chile://", 0) != 0 ||
          entry.path.find_first_of("?#") != std::string::npos ||
          entry.file_path.empty() || entry.file_path[0] == '/' ||
          entry.file_path[0] == '\\' ||
          entry.file_path.find(':') != std::string::npos ||
          entry.file_path.find("..") != std::string::npos)
      {
        continue;
      }
      pages.push_back(std::move(entry));
    }
    return pages;
  }

  struct SavedPage
  {
    std::string url;
    std::string title;
    double timestamp = 0;
  };

  bool IsExternalPage(const std::string &url)
  {
    std::string lower = url;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char character)
                   { return static_cast<char>(std::tolower(character)); });
    return lower.rfind("http://", 0) == 0 ||
           lower.rfind("https://", 0) == 0;
  }

  bool IsBookmarkableUrl(const std::string &url)
  {
    if (url.empty())
      return false;

    std::string lower = url;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char character)
                   { return static_cast<char>(std::tolower(character)); });
    return lower.rfind("javascript:", 0) != 0;
  }

  std::wstring ChileDataFile(const std::wstring &file_name)
  {
    wchar_t local_app_data[MAX_PATH] = {};
    const DWORD length = GetEnvironmentVariableW(
        L"LOCALAPPDATA", local_app_data, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
    {
      MessageBoxW(nullptr, L"Chile could not resolve LOCALAPPDATA.",
                  L"Chile", MB_OK | MB_ICONERROR);
      return {};
    }

    std::wstring directory(local_app_data, length);
    directory += L"\\Chile";
    if (!CreateDirectoryW(directory.c_str(), nullptr) &&
        GetLastError() != ERROR_ALREADY_EXISTS)
    {
      MessageBoxW(nullptr, L"Chile could not create its app-data directory.",
                  L"Chile", MB_OK | MB_ICONERROR);
      return {};
    }
    return directory + L"\\" + file_name;
  }

  bool IsChileUiFrame(CefRefPtr<CefFrame> frame)
  {
    if (!frame)
      return false;

    std::string prefix = "file:///" + kChileUiDirectory;
    std::string url = frame->GetURL().ToString();
    std::replace(prefix.begin(), prefix.end(), '\\', '/');
    std::transform(prefix.begin(), prefix.end(), prefix.begin(),
                   [](unsigned char character)
                   { return static_cast<char>(std::tolower(character)); });
    std::transform(url.begin(), url.end(), url.begin(),
                   [](unsigned char character)
                   { return static_cast<char>(std::tolower(character)); });
    return url.rfind(prefix, 0) == 0;
  }

  std::vector<SavedPage> LoadSavedPages(const std::wstring &file_name)
  {
    const std::wstring path = ChileDataFile(file_name);
    if (path.empty())
      return {};

    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
      const DWORD error = GetLastError();
      if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
        return {};
      MessageBoxW(nullptr, L"Chile could not access saved browser data.",
                  L"Chile", MB_OK | MB_ICONERROR);
      return {};
    }

    std::ifstream file(std::filesystem::path(path), std::ios::binary);
    if (!file)
    {
      MessageBoxW(nullptr, L"Chile could not read saved browser data.",
                  L"Chile", MB_OK | MB_ICONERROR);
      return {};
    }

    const std::string json((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
    CefRefPtr<CefValue> value = CefParseJSON(json, JSON_PARSER_RFC);
    if (!value || value->GetType() != VTYPE_LIST)
    {
      MessageBoxW(nullptr, L"Chile found invalid saved browser data.",
                  L"Chile", MB_OK | MB_ICONERROR);
      return {};
    }

    std::vector<SavedPage> entries;
    CefRefPtr<CefListValue> list = value->GetList();
    for (size_t index = 0; index < list->GetSize(); ++index)
    {
      CefRefPtr<CefDictionaryValue> item = list->GetDictionary(index);
      if (!item || item->GetType("url") != VTYPE_STRING)
        continue;

      SavedPage entry;
      entry.url = item->GetString("url").ToString();
      if (item->GetType("title") == VTYPE_STRING)
        entry.title = item->GetString("title").ToString();
      if (item->GetType("timestamp") == VTYPE_DOUBLE)
        entry.timestamp = item->GetDouble("timestamp");
      if (!entry.url.empty())
        entries.push_back(std::move(entry));
    }
    return entries;
  }

  std::string SerializeSavedPages(const std::vector<SavedPage> &entries)
  {
    CefRefPtr<CefListValue> list = CefListValue::Create();
    list->SetSize(entries.size());
    for (size_t index = 0; index < entries.size(); ++index)
    {
      CefRefPtr<CefDictionaryValue> item = CefDictionaryValue::Create();
      item->SetString("url", entries[index].url);
      item->SetString("title", entries[index].title);
      item->SetDouble("timestamp", entries[index].timestamp);
      list->SetDictionary(index, item);
    }

    CefRefPtr<CefValue> value = CefValue::Create();
    value->SetList(list);
    return CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString();
  }

  bool SaveSavedPages(const std::wstring &file_name,
                      const std::vector<SavedPage> &entries)
  {
    const std::wstring path = ChileDataFile(file_name);
    if (path.empty())
      return false;

    const std::wstring temporary_path = path + L".tmp";
    const std::string json = SerializeSavedPages(entries);
    std::ofstream file(std::filesystem::path(temporary_path),
                       std::ios::binary | std::ios::trunc);
    if (!file)
    {
      MessageBoxW(nullptr, L"Chile could not save browser data.",
                  L"Chile", MB_OK | MB_ICONERROR);
      return false;
    }

    file.write(json.data(), static_cast<std::streamsize>(json.size()));
    file.close();
    if (!file ||
        !MoveFileExW(temporary_path.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
      DeleteFileW(temporary_path.c_str());
      MessageBoxW(nullptr, L"Chile could not save browser data.",
                  L"Chile", MB_OK | MB_ICONERROR);
      return false;
    }
    return true;
  }

  void RecordHistory(const std::string &url)
  {
    if (!IsExternalPage(url))
      return;

    std::vector<SavedPage> entries = LoadSavedPages(L"history.json");
    const double timestamp = static_cast<double>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
    entries.push_back({url, url, timestamp});
    if (entries.size() > 1000)
      entries.erase(entries.begin(), entries.begin() + (entries.size() - 1000));
    SaveSavedPages(L"history.json", entries);
  }

  void UpdateHistoryTitle(const std::string &url, const std::string &title)
  {
    if (!IsExternalPage(url) || title.empty())
      return;

    std::vector<SavedPage> entries = LoadSavedPages(L"history.json");
    for (auto item = entries.rbegin(); item != entries.rend(); ++item)
    {
      if (item->url == url)
      {
        item->title = title;
        SaveSavedPages(L"history.json", entries);
        return;
      }
    }
  }

  bool AddBookmark(const std::string &url, const std::string &title)
  {
    if (!IsBookmarkableUrl(url))
      return false;

    std::vector<SavedPage> entries = LoadSavedPages(L"bookmarks.json");
    for (SavedPage &item : entries)
    {
      if (item.url == url)
      {
        item.title = title.empty() ? url : title;
        return SaveSavedPages(L"bookmarks.json", entries);
      }
    }
    entries.push_back({url, title.empty() ? url : title, 0});
    return SaveSavedPages(L"bookmarks.json", entries);
  }

  bool RemoveBookmark(const std::string &url)
  {
    std::vector<SavedPage> entries = LoadSavedPages(L"bookmarks.json");
    const size_t original_size = entries.size();
    entries.erase(std::remove_if(entries.begin(), entries.end(),
                                 [&url](const SavedPage &item)
                                 { return item.url == url; }),
                  entries.end());
    if (entries.size() == original_size)
      return false;
    return SaveSavedPages(L"bookmarks.json", entries);
  }

  std::string GetCommandParameter(const std::string &url,
                                 const std::string &name)
  {
    const size_t query_pos = url.find('?');
    if (query_pos == std::string::npos)
      return {};

    size_t position = query_pos + 1;
    while (position < url.size())
    {
      const size_t end = url.find_first_of("&#", position);
      const std::string pair = url.substr(
          position, end == std::string::npos ? std::string::npos
                                             : end - position);
      const size_t equals = pair.find('=');
      const std::string key = pair.substr(0, equals);
      if (key == name && equals != std::string::npos)
      {
        return CefURIDecode(
                   pair.substr(equals + 1), true,
                   static_cast<cef_uri_unescape_rule_t>(
                       UU_PATH_SEPARATORS |
                       UU_URL_SPECIAL_CHARS_EXCEPT_PATH_SEPARATORS))
            .ToString();
      }
      if (end == std::string::npos || url[end] == '#')
        break;
      position = end + 1;
    }
    return {};
  }

  void ExecuteSavedPages(CefRefPtr<CefFrame> frame,
                         const std::string &function,
                         const std::wstring &file_name)
  {
    if (!frame || !frame->IsValid())
      return;
    const std::string js = "window." + function + " && window." + function +
                           "(" + SerializeSavedPages(
                                     LoadSavedPages(file_name)) +
                           ");";
    frame->ExecuteJavaScript(js, frame->GetURL(), 0);
  }

  double GetChileMemoryMB()
  {
    double total_bytes = 0.0;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if (snap == INVALID_HANDLE_VALUE)
      return 0.0;

    PROCESSENTRY32W pe = {sizeof(pe)};

    if (Process32FirstW(snap, &pe))
    {
      do
      {
        if (_wcsicmp(pe.szExeFile, L"Chile.exe") == 0)
        {
          HANDLE hProc = OpenProcess(
              PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ,
              FALSE,
              pe.th32ProcessID);

          if (hProc)
          {
            PROCESS_MEMORY_COUNTERS pmc = {sizeof(pmc)};

            if (GetProcessMemoryInfo(hProc, &pmc, sizeof(pmc)))
            {
              total_bytes += static_cast<double>(
                  pmc.WorkingSetSize);
            }

            CloseHandle(hProc);
          }
        }

      } while (Process32NextW(snap, &pe));
    }

    CloseHandle(snap);

    return total_bytes / (1024.0 * 1024.0);
  }

  void UpdateChileMemory(CefRefPtr<CefFrame> frame)
  {
    CEF_REQUIRE_UI_THREAD();

    if (!frame || !frame->IsValid())
      return;

    MEMORYSTATUSEX mem = {};
    mem.dwLength = sizeof(mem);

    if (!GlobalMemoryStatusEx(&mem))
      return;

    double memory_mb = GetChileMemoryMB();

    double memory_percent = 0.0;

    if (mem.ullTotalPhys > 0)
    {
      memory_percent =
          (memory_mb * 1024.0 * 1024.0 /
           static_cast<double>(mem.ullTotalPhys)) *
          100.0;
    }

    std::ostringstream js;

    js << std::fixed << std::setprecision(1);

    js << "if (typeof window.onChileMemoryUpdate === 'function') {"
       << "window.onChileMemoryUpdate({"
       << "memoryUsage: " << memory_mb << ","
       << "memoryUsagePercent: " << memory_percent
       << "});"
       << "}";

    frame->ExecuteJavaScript(
        js.str(),
        frame->GetURL(),
        0);
  }
}
namespace
{

  SimpleHandler *g_instance = nullptr;

  std::string GetDataURI(const std::string &data, const std::string &mime_type)
  {
    return "data:" + mime_type + ";base64," +
           CefURIEncode(CefBase64Encode(data.data(), data.size()), false)
               .ToString();
  }

} // namespace

SimpleHandler::SimpleHandler(bool is_alloy_style)
    : is_alloy_style_(is_alloy_style)
{
  DCHECK(!g_instance);
  g_instance = this;
}

SimpleHandler::~SimpleHandler()
{
  g_instance = nullptr;
}

SimpleHandler *SimpleHandler::GetInstance()
{
  return g_instance;
}

void SimpleHandler::OnGotFocus(CefRefPtr<CefBrowser> browser)
{
  chile_tabs::TabManager::Get().SetActiveTabForBrowser(browser);
}

bool SimpleHandler::OnPreKeyEvent(CefRefPtr<CefBrowser> browser,
                                  const CefKeyEvent &event,
                                  CefEventHandle os_event,
                                  bool *is_keyboard_shortcut)
{
  CEF_REQUIRE_UI_THREAD();

  if (event.type != KEYEVENT_RAWKEYDOWN)
  {
    return false;
  }

  bool alt = (event.modifiers & EVENTFLAG_ALT_DOWN) != 0;
  bool ctrl = (event.modifiers & EVENTFLAG_CONTROL_DOWN) != 0;
  auto active = chile_tabs::TabManager::Get().GetActiveBrowser();

  if (ctrl && event.windows_key_code == 'T')
  {
    chile_tabs::TabManager::Get().CreateTab("chile://home");
    return true;
  }

  if (ctrl && event.windows_key_code == 'W')
  {
    chile_tabs::TabManager::Get().CloseActiveTab();
    return true;
  }

  if (ctrl && event.windows_key_code == 'H')
  {
    if (active)
      active->GetMainFrame()->LoadURL("chile://history");
    return true;
  }

  if (ctrl && event.windows_key_code == VK_TAB)
  {
    chile_tabs::TabManager::Get().NextTab();
    return true;
  }

  if (alt && event.windows_key_code == VK_LEFT)
  {
    if (active && active->CanGoBack())
      active->GoBack();
    return true;
  }

  if (alt && event.windows_key_code == VK_RIGHT)
  {
    if (active && active->CanGoForward())
      active->GoForward();
    return true;
  }

  if (alt && event.windows_key_code == VK_HOME)
  {
    if (active)
      active->GetMainFrame()->LoadURL("chile://home");
    return true;
  }

  if (event.windows_key_code == VK_F5 || (ctrl && event.windows_key_code == 'R'))
  {
    if (active)
      active->Reload();
    return true;
  }

  if (event.windows_key_code == VK_F11)
  {
    HWND child = browser->GetHost()->GetWindowHandle();
    HWND root = child ? GetAncestor(child, GA_ROOT) : nullptr;
    if (root)
    {
      static WINDOWPLACEMENT prev_wp = {sizeof(WINDOWPLACEMENT)};
      DWORD style = GetWindowLong(root, GWL_STYLE);
      if (style & WS_OVERLAPPEDWINDOW)
      {
        MONITORINFO mi = {sizeof(mi)};
        if (GetWindowPlacement(root, &prev_wp) &&
            GetMonitorInfo(MonitorFromWindow(root, MONITOR_DEFAULTTOPRIMARY),
                           &mi))
        {
          SetWindowLong(root, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
          SetWindowPos(root, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                       mi.rcMonitor.right - mi.rcMonitor.left,
                       mi.rcMonitor.bottom - mi.rcMonitor.top,
                       SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
      }
      else
      {
        SetWindowLong(root, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(root, &prev_wp);
        SetWindowPos(root, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
      }
    }
    return true;
  }

  return false;
}

void SimpleHandler::OnTitleChange(CefRefPtr<CefBrowser> browser,
                                  const CefString &title)
{
  CEF_REQUIRE_UI_THREAD();
  PlatformTitleChange(browser, "Chile Browser");
  if (!chile_tabs::TabManager::Get().IsShellBrowser(browser))
  {
    chile_tabs::TabManager::Get().UpdateTitle(browser, title.ToString());
    CefRefPtr<CefFrame> main_frame = browser->GetMainFrame();
    if (main_frame)
      UpdateHistoryTitle(main_frame->GetURL().ToString(), title.ToString());
  }
}

void SimpleHandler::OnAddressChange(CefRefPtr<CefBrowser> browser,
                                    CefRefPtr<CefFrame> frame,
                                    const CefString &url)
{
  CEF_REQUIRE_UI_THREAD();
  if (frame->IsMain() &&
      !chile_tabs::TabManager::Get().IsShellBrowser(browser))
  {
    chile_tabs::TabManager::Get().UpdateUrl(browser, url.ToString());
  }
}

void SimpleHandler::OnAfterCreated(CefRefPtr<CefBrowser> browser)
{
  CEF_REQUIRE_UI_THREAD();
  browser_list_.push_back(browser);
}

bool SimpleHandler::OnBeforePopup(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    int popup_id,
    const CefString &target_url,
    const CefString &target_frame_name,
    CefLifeSpanHandler::WindowOpenDisposition target_disposition,
    bool user_gesture,
    const CefPopupFeatures &popupFeatures,
    CefWindowInfo &windowInfo,
    CefRefPtr<CefClient> &client,
    CefBrowserSettings &settings,
    CefRefPtr<CefDictionaryValue> &extra_info,
    bool *no_javascript_access)
{
  CEF_REQUIRE_UI_THREAD();
  std::string url = target_url.ToString();
  if (!url.empty())
  {
    chile_tabs::TabManager::Get().CreateTab(url);
  }
  return true;
}

bool SimpleHandler::DoClose(CefRefPtr<CefBrowser> browser)
{
  CEF_REQUIRE_UI_THREAD();
  if (chile_tabs::TabManager::Get().IsShellBrowser(browser))
  {
    is_closing_ = true;
  }
  return false;
}

void SimpleHandler::OnBeforeClose(CefRefPtr<CefBrowser> browser)
{
  CEF_REQUIRE_UI_THREAD();

  if (is_closing_)
  {
    HWND child_hwnd = browser->GetHost()->GetWindowHandle();
    HWND root_hwnd = child_hwnd ? GetAncestor(child_hwnd, GA_ROOT) : nullptr;
    if (root_hwnd)
    {
      WINDOWPLACEMENT wp = {};
      wp.length = sizeof(WINDOWPLACEMENT);
      if (GetWindowPlacement(root_hwnd, &wp))
      {
        std::ofstream out(
            "../chile_ui/window_state.bin",
            std::ios::binary);
        if (out.is_open())
        {
          out.write(reinterpret_cast<const char *>(&wp), sizeof(WINDOWPLACEMENT));
        }
      }
    }
  }

  for (auto bit = browser_list_.begin(); bit != browser_list_.end(); ++bit)
  {
    if ((*bit)->IsSame(browser))
    {
      browser_list_.erase(bit);
      break;
    }
  }

  if (browser_list_.empty() && is_closing_)
  {
    CefQuitMessageLoop();
  }
}

void SimpleHandler::OnLoadEnd(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    int httpStatusCode)
{
  CEF_REQUIRE_UI_THREAD();

  if (!frame || !frame->IsMain())
    return;

  std::string url = frame->GetURL().ToString();

  if (url.find("search.html") != std::string::npos)
  {
    chile_server::FetchWeather(frame);
    UpdateChileMemory(frame);
    return;
  }

  if (chile_tabs::TabManager::Get().IsShellBrowser(browser))
  {
    ExecuteSavedPages(frame, "updateChileBookmarks", L"bookmarks.json");
    chile_tabs::TabManager::Get().BroadcastState();
    return;
  }

  if (IsExternalPage(url))
    RecordHistory(url);

  if (url.find("history.html") != std::string::npos)
  {
    ExecuteSavedPages(frame, "setChileHistory", L"history.json");
    return;
  }

  if (url.find("bookmarks.html") != std::string::npos)
  {
    ExecuteSavedPages(frame, "setChileBookmarks", L"bookmarks.json");
    return;
  }

  size_t q_pos = url.find("results.html?q=");

  if (q_pos != std::string::npos)
  {
    size_t val_start = q_pos + 15;
    size_t amp_pos = url.find('&', val_start);

    std::string raw_q = url.substr(
        val_start,
        amp_pos == std::string::npos
            ? std::string::npos
            : amp_pos - val_start);

    std::string query = CefURIDecode(
                            raw_q,
                            true,
                            static_cast<cef_uri_unescape_rule_t>(
                                UU_SPACES | UU_URL_SPECIAL_CHARS_EXCEPT_PATH_SEPARATORS))
                            .ToString();

    chile_server::FetchSearchResults(frame, query);
    chile_server::FetchImageSearchResults(frame, query);
    return;
  }

  if (url.find("system.html") != std::string::npos)
  {
    SYSTEM_INFO sys_info = {};
    GetNativeSystemInfo(&sys_info);

    MEMORYSTATUSEX mem = {};
    mem.dwLength = sizeof(mem);
    GlobalMemoryStatusEx(&mem);

    double ram_gb =
        static_cast<double>(mem.ullTotalPhys) /
        (1024.0 * 1024.0 * 1024.0);

    char exe_path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, exe_path, MAX_PATH);

    std::string safe_exe = exe_path;

    for (char &c : safe_exe)
    {
      if (c == '\\')
        c = '/';
    }

    std::ostringstream js;

    js << "window.onChileSystemInfo && window.onChileSystemInfo({"
       << "cefVersion: 'CEF " << CEF_VERSION << " / Chromium "
       << CHROME_VERSION_MAJOR << "." << CHROME_VERSION_MINOR << "."
       << CHROME_VERSION_BUILD << "." << CHROME_VERSION_PATCH << "',"
       << "os: 'Windows x64',"
       << "cpu: '" << sys_info.dwNumberOfProcessors << " logical processors',"
       << "ram: '" << static_cast<int>(ram_gb + 0.5) << " GB physical RAM',"
       << "exePath: '" << safe_exe << "'"
       << "});";

    frame->ExecuteJavaScript(js.str(), frame->GetURL(), 0);
  }
}
void SimpleHandler::OnLoadError(CefRefPtr<CefBrowser> browser,
                                CefRefPtr<CefFrame> frame,
                                ErrorCode errorCode,
                                const CefString &errorText,
                                const CefString &failedUrl)
{
  CEF_REQUIRE_UI_THREAD();

  if (!is_alloy_style_ || errorCode == ERR_ABORTED)
  {
    return;
  }

  std::stringstream ss;
  ss << "<html><body bgcolor=\"white\">"
        "<h2>Failed to load URL "
     << std::string(failedUrl) << " with error " << std::string(errorText)
     << " (" << errorCode << ").</h2></body></html>";

  frame->LoadURL(GetDataURI(ss.str(), "text/html"));
}

CefResourceRequestHandler::ReturnValue SimpleHandler::OnBeforeResourceLoad(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefRefPtr<CefRequest> request,
    CefRefPtr<CefCallback> callback)
{
  CEF_REQUIRE_IO_THREAD();
  std::string url = request->GetURL().ToString();
  if (chile_adblock::AdBlocker::Get().ShouldBlock(url))
  {
    return RV_CANCEL;
  }
  return RV_CONTINUE;
}

bool SimpleHandler::OnBeforeBrowse(CefRefPtr<CefBrowser> browser,
                                   CefRefPtr<CefFrame> frame,
                                   CefRefPtr<CefRequest> request,
                                   bool user_gesture,
                                   bool is_redirect)
{
  CEF_REQUIRE_UI_THREAD();

  std::string url = request->GetURL().ToString();

  if (url.rfind("chile://history/clear", 0) == 0)
  {
    if (!IsChileUiFrame(frame))
      return true;
    SaveSavedPages(L"history.json", {});
    ExecuteSavedPages(frame, "setChileHistory", L"history.json");
    return true;
  }

  if (url.rfind("chile://bookmark/add?", 0) == 0)
  {
    if (!IsChileUiFrame(frame))
      return true;
    const std::string bookmark_url = GetCommandParameter(url, "url");
    const std::string title = GetCommandParameter(url, "title");
    if (!AddBookmark(bookmark_url, title))
    {
      MessageBoxW(nullptr, L"This URL cannot be bookmarked.",
                  L"Chile", MB_OK | MB_ICONWARNING);
    }
    const std::string callback =
        chile_tabs::TabManager::Get().IsShellBrowser(browser)
            ? "updateChileBookmarks"
            : "setChileBookmarks";
    ExecuteSavedPages(frame, callback, L"bookmarks.json");
    ExecuteSavedPages(chile_tabs::TabManager::Get().GetShellFrame(),
                      "updateChileBookmarks", L"bookmarks.json");
    return true;
  }

  if (url.rfind("chile://bookmark/remove?", 0) == 0)
  {
    if (!IsChileUiFrame(frame))
      return true;
    const std::string bookmark_url = GetCommandParameter(url, "url");
    if (!RemoveBookmark(bookmark_url))
    {
      MessageBoxW(nullptr, L"Chile could not remove that bookmark.",
                  L"Chile", MB_OK | MB_ICONERROR);
    }
    const std::string callback =
        chile_tabs::TabManager::Get().IsShellBrowser(browser)
            ? "updateChileBookmarks"
            : "setChileBookmarks";
    ExecuteSavedPages(frame, callback, L"bookmarks.json");
    ExecuteSavedPages(chile_tabs::TabManager::Get().GetShellFrame(),
                      "updateChileBookmarks", L"bookmarks.json");
    return true;
  }

  if (url.rfind("chile://tab/", 0) == 0)
  {
    auto &tm = chile_tabs::TabManager::Get();
    auto active = tm.GetActiveBrowser();
    auto parse_tab_ids = [](const std::string &raw_ids)
    {
      std::vector<int> ids;
      std::stringstream ids_stream(raw_ids);
      std::string raw_id;
      while (std::getline(ids_stream, raw_id, ','))
      {
        int id = 0;
        const char *begin = raw_id.data();
        const char *end = begin + raw_id.size();
        const auto result = std::from_chars(begin, end, id);
        if (result.ec != std::errc() || result.ptr != end)
        {
          ids.clear();
          break;
        }
        ids.push_back(id);
      }
      return ids;
    };

    if (url == "chile://tab/new")
    {
      tm.CreateTab("chile://home");
    }
    else if (url.rfind("chile://tab/reorder?ids=", 0) == 0)
    {
      const size_t ids_pos = url.find("ids=");
      std::vector<int> ordered_ids =
          parse_tab_ids(url.substr(ids_pos + 4));
      if (!ordered_ids.empty())
        tm.ReorderTabs(ordered_ids);
    }
    else if (url.rfind("chile://tab/split?", 0) == 0)
    {
      std::vector<int> split_ids;
      const size_t ids_pos = url.find("ids=");
      const size_t ids_end = url.find('&', ids_pos);
      if (ids_pos != std::string::npos)
      {
        std::string raw_ids = url.substr(
            ids_pos + 4,
            ids_end == std::string::npos ? std::string::npos : ids_end - ids_pos - 4);
        split_ids = parse_tab_ids(raw_ids);
      }

      int split_active_id = split_ids.empty() ? -1 : split_ids.front();
      const size_t active_pos = url.find("active=");
      if (active_pos != std::string::npos)
      {
        const std::string raw_active_id = url.substr(active_pos + 7);
        const char *begin = raw_active_id.data();
        const char *end = begin + raw_active_id.size();
        const auto result = std::from_chars(begin, end, split_active_id);
        if (result.ec != std::errc() || result.ptr != end)
        {
          split_ids.clear();
        }
      }
      tm.SetSplitTabs(split_ids, split_active_id);
    }
    else if (url == "chile://tab/exit-split")
    {
      tm.ExitSplit();
    }
    else if (url == "chile://tab/activate-split")
    {
      tm.ActivateSplit();
    }
    else if (url.rfind("chile://tab/switch?id=", 0) == 0)
    {
      tm.SwitchTab(std::stoi(url.substr(22)));
    }
    else if (url.rfind("chile://tab/close?id=", 0) == 0)
    {
      tm.CloseTab(std::stoi(url.substr(21)));
    }
    else if (url == "chile://tab/back" && active && active->CanGoBack())
    {
      active->GoBack();
    }
    else if (url == "chile://tab/forward" && active && active->CanGoForward())
    {
      active->GoForward();
    }
    else if (url == "chile://tab/reload" && active)
    {
      active->Reload();
    }
    else if (url == "chile://tab/home" && active)
    {
      active->GetMainFrame()->LoadURL("chile://home");
    }
    else if (url.rfind("chile://tab/nav?q=", 0) == 0 && active)
    {
      std::string raw = CefURIDecode(
                            url.substr(18), true,
                            static_cast<cef_uri_unescape_rule_t>(
                                UU_SPACES | UU_URL_SPECIAL_CHARS_EXCEPT_PATH_SEPARATORS))
                            .ToString();

      const std::vector<InternalPage> internal_pages = LoadInternalPages();
      std::string bang, rest, word;
      std::istringstream iss(raw);
      while (iss >> word)
      {
        std::string normalized_word = word;
        std::transform(normalized_word.begin(), normalized_word.end(),
                       normalized_word.begin(),
                       [](unsigned char character)
                       { return static_cast<char>(std::tolower(character)); });

        bool is_internal_bang = false;
        if (!normalized_word.empty() && normalized_word[0] == '!')
        {
          const std::string name = NormalizeInternalName(normalized_word.substr(1));
          for (const InternalPage &page : internal_pages)
          {
            if (NormalizeInternalName(page.name) == name)
            {
              is_internal_bang = true;
              break;
            }
          }
        }

        const bool is_search_bang =
            normalized_word == "!yt" || normalized_word == "!gh" ||
            normalized_word == "!w" || normalized_word == "!r" ||
            normalized_word == "!g" || normalized_word == "!mdn";
        if (bang.empty() && (is_search_bang || is_internal_bang))
        {
          bang = normalized_word;
        }
        else
        {
          if (!rest.empty())
            rest += " ";
          rest += word;
        }
      }
      std::string enc_rest = CefURIEncode(rest, false).ToString();

      auto internal_page = std::find_if(
          internal_pages.begin(), internal_pages.end(),
          [&bang](const InternalPage &page)
          {
            return bang == "!" + NormalizeInternalName(page.name);
          });
      if (internal_page != internal_pages.end())
      {
        active->GetMainFrame()->LoadURL(internal_page->path);
      }
      else if (bang == "!yt")
      {
        active->GetMainFrame()->LoadURL(
            rest.empty()
                ? "https://www.youtube.com"
                : "https://www.youtube.com"
                  "/results?search_query=" +
                      enc_rest);
      }
      else if (bang == "!gh")
      {
        active->GetMainFrame()->LoadURL(
            rest.empty()
                ? "https://github.com"
                : "https://github.com"
                  "/search?q=" +
                      enc_rest);
      }
      else if (bang == "!w")
      {
        active->GetMainFrame()->LoadURL(
            rest.empty()
                ? "https://en.wikipedia.org"
                : "https://en.wikipedia.org"
                  "/w/index.php?search=" +
                      enc_rest);
      }
      else if (bang == "!r")
      {
        active->GetMainFrame()->LoadURL(
            rest.empty()
                ? "https://www.reddit.com"
                : "https://www.reddit.com"
                  "/search/?q=" +
                      enc_rest);
      }
      else if (bang == "!g")
      {
        active->GetMainFrame()->LoadURL(
            rest.empty()
                ? "https://www.google.com"
                : "https://www.google.com"
                  "/search?q=" +
                      enc_rest);
      }
      else if (bang == "!mdn")
      {
        active->GetMainFrame()->LoadURL(
            rest.empty()
                ? "https://developer.mozilla.org"
                : "https://developer.mozilla.org"
                  "/en-US/search?q=" +
                      enc_rest);
      }
      else if (raw.rfind("chile://", 0) == 0 || raw.rfind("http://", 0) == 0 ||
               raw.rfind("https://", 0) == 0 || raw.rfind("file://", 0) == 0)
      {
        active->GetMainFrame()->LoadURL(raw);
      }
      else if (raw.find('.') != std::string::npos &&
               raw.find(' ') == std::string::npos)
      {
        active->GetMainFrame()->LoadURL("https://" + raw);
      }
      else
      {
        active->GetMainFrame()->LoadURL(
            "chile://search?q=" + CefURIEncode(raw, false).ToString());
      }
    }
    return true;
  }

  if (url.rfind("chile://", 0) == 0)
  {
    const std::string base_dir = "file:///" + kChileUiDirectory;
    const std::vector<InternalPage> internal_pages = LoadInternalPages();
    const size_t suffix_position = url.find_first_of("?#");
    const std::string route =
        suffix_position == std::string::npos ? url : url.substr(0, suffix_position);
    const std::string suffix =
        suffix_position == std::string::npos ? "" : url.substr(suffix_position);

    for (const InternalPage &page : internal_pages)
    {
      if (route == page.path)
      {
        std::string file_path = page.file_path;
        std::replace(file_path.begin(), file_path.end(), '\\', '/');
        frame->LoadURL(base_dir + file_path + suffix);
        return true;
      }
    }
  }

  return false;
}

void SimpleHandler::ShowMainWindow()
{
  if (!CefCurrentlyOn(TID_UI))
  {
    CefPostTask(TID_UI, base::BindOnce(&SimpleHandler::ShowMainWindow, this));
    return;
  }
  if (browser_list_.empty())
  {
    return;
  }
  auto main_browser = browser_list_.front();
  if (auto browser_view = CefBrowserView::GetForBrowser(main_browser))
  {
    if (auto window = browser_view->GetWindow())
    {
      window->Show();
    }
  }
  else if (is_alloy_style_)
  {
    PlatformShowWindow(main_browser);
  }
}

void SimpleHandler::CloseAllBrowsers(bool force_close)
{
  if (!CefCurrentlyOn(TID_UI))
  {
    CefPostTask(TID_UI, base::BindOnce(&SimpleHandler::CloseAllBrowsers, this,
                                       force_close));
    return;
  }

  is_closing_ = true;

  if (browser_list_.empty())
  {
    return;
  }

  for (const auto &browser : browser_list_)
  {
    browser->GetHost()->CloseBrowser(force_close);
  }
}

#if !defined(OS_MAC)
void SimpleHandler::PlatformShowWindow(CefRefPtr<CefBrowser> browser)
{
  NOTIMPLEMENTED();
}
#endif

bool SimpleHandler::OnShowPermissionPrompt(
    CefRefPtr<CefBrowser> browser,
    uint64_t prompt_id,
    const CefString &requesting_origin,
    uint32_t requested_permissions,
    CefRefPtr<CefPermissionPromptCallback> callback)
{
  CEF_REQUIRE_UI_THREAD();
  if (requesting_origin.ToString().rfind("file://", 0) == 0 &&
      (requested_permissions & CEF_PERMISSION_TYPE_GEOLOCATION))
  {
    callback->Continue(CEF_PERMISSION_RESULT_ACCEPT);
    return true;
  }
  return false;
}

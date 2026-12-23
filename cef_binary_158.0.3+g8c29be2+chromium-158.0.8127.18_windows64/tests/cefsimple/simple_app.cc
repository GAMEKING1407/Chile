// Copyright (c) 2013 The Chromium Embedded Framework Authors. All rights
// reserved. Use of this source code is governed by a BSD-style license that
// can be found in the LICENSE file.

#include "tests/cefsimple/simple_app.h"

#include <windows.h>

#include <fstream>
#include <string>
#include <vector>

#include "include/cef_browser.h"
#include "include/cef_command_line.h"
#include "include/cef_image.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_window.h"
#include "include/wrapper/cef_helpers.h"
#include "tests/cefsimple/simple_handler.h"
#include "tests/cefsimple/tab_manager.h"

namespace
{

  bool IsFirstLaunch()
  {
    wchar_t local_app_data[MAX_PATH];
    DWORD local_app_data_length = GetEnvironmentVariableW(
        L"LOCALAPPDATA", local_app_data, MAX_PATH);
    if (local_app_data_length == 0 || local_app_data_length >= MAX_PATH)
    {
      MessageBoxW(nullptr,
                  L"Chile could not determine the local app data folder. The welcome page may appear again.",
                  L"Chile", MB_OK | MB_ICONWARNING);
      return true;
    }

    std::wstring data_dir(local_app_data, local_app_data_length);
    data_dir += L"\\Chile";
    if (!CreateDirectoryW(data_dir.c_str(), nullptr) &&
        GetLastError() != ERROR_ALREADY_EXISTS)
    {
      MessageBoxW(nullptr,
                  L"Chile could not save its first-run state. The welcome page may appear again.",
                  L"Chile", MB_OK | MB_ICONWARNING);
      return true;
    }

    std::wstring marker_path = data_dir + L"\\welcome-seen";
    HANDLE marker = CreateFileW(marker_path.c_str(), GENERIC_WRITE,
                                FILE_SHARE_READ, nullptr, CREATE_NEW,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (marker != INVALID_HANDLE_VALUE)
    {
      CloseHandle(marker);
      return true;
    }

    DWORD error = GetLastError();
    if (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS)
    {
      return false;
    }

    MessageBoxW(nullptr,
                L"Chile could not save its first-run state. The welcome page may appear again.",
                L"Chile", MB_OK | MB_ICONWARNING);
    return true;
  }

  class SimpleBrowserViewDelegate : public CefBrowserViewDelegate
  {
  public:
    SimpleBrowserViewDelegate(cef_runtime_style_t runtime_style,
                              bool is_shell = false)
        : runtime_style_(runtime_style), is_shell_(is_shell) {}

    SimpleBrowserViewDelegate(const SimpleBrowserViewDelegate &) = delete;
    SimpleBrowserViewDelegate &operator=(const SimpleBrowserViewDelegate &) =
        delete;

    CefSize GetPreferredSize(CefRefPtr<CefView> view) override
    {
      if (is_shell_)
      {
        return CefSize(1280, 112);
      }
      return CefSize(1280, 756);
    }

    bool OnPopupBrowserViewCreated(CefRefPtr<CefBrowserView> browser_view,
                                   CefRefPtr<CefBrowserView> popup_browser_view,
                                   bool is_devtools) override
    {
      return false;
    }

    cef_runtime_style_t GetBrowserRuntimeStyle() override
    {
      return runtime_style_;
    }

  private:
    const cef_runtime_style_t runtime_style_;
    const bool is_shell_;
    IMPLEMENT_REFCOUNTING(SimpleBrowserViewDelegate);
  };

  class SimpleWindowDelegate : public CefWindowDelegate
  {
  public:
    SimpleWindowDelegate(CefRefPtr<CefBrowserView> shell_view,
                         CefRefPtr<SimpleHandler> handler,
                         const std::string &initial_url,
                         cef_runtime_style_t runtime_style,
                         cef_show_state_t initial_show_state)
        : shell_view_(shell_view),
          handler_(handler),
          initial_url_(initial_url),
          runtime_style_(runtime_style),
          initial_show_state_(initial_show_state) {}

    SimpleWindowDelegate(const SimpleWindowDelegate &) = delete;
    SimpleWindowDelegate &operator=(const SimpleWindowDelegate &) = delete;

    void OnWindowCreated(CefRefPtr<CefWindow> window) override
    {
      std::ifstream file("../chile_ui/icon.png",
                         std::ios::binary | std::ios::ate);
      if (file.is_open())
      {
        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);
        std::vector<char> buffer(size);
        if (file.read(buffer.data(), size))
        {
          CefRefPtr<CefImage> image = CefImage::CreateImage();
          image->AddPNG(1.0f, buffer.data(), buffer.size());
          window->SetWindowIcon(image);
          window->SetWindowAppIcon(image);
        }
      }

      auto view_delegate = new SimpleBrowserViewDelegate(runtime_style_, false);
      chile_tabs::TabManager::Get().Init(window, shell_view_, handler_,
                                         view_delegate);

      if (initial_show_state_ != CEF_SHOW_STATE_HIDDEN)
      {
        window->Show();

        HWND hwnd = window->GetWindowHandle();
        if (hwnd)
        {
          std::ifstream in(
              "../chile_ui/window_state.bin",
              std::ios::binary);
          WINDOWPLACEMENT wp = {};
          if (in.is_open() &&
              in.read(reinterpret_cast<char *>(&wp), sizeof(WINDOWPLACEMENT)) &&
              wp.length == sizeof(WINDOWPLACEMENT))
          {
            SetWindowPlacement(hwnd, &wp);
          }
        }
        window->SetFullscreen(true);
      }

      chile_tabs::TabManager::Get().CreateTab(initial_url_);
    }

    void OnWindowBoundsChanged(CefRefPtr<CefWindow> window,
                               const CefRect &new_bounds) override
    {
      chile_tabs::TabManager::Get().Layout();
    }

    void OnWindowDestroyed(CefRefPtr<CefWindow> window) override
    {
      shell_view_ = nullptr;
    }

    bool CanClose(CefRefPtr<CefWindow> window) override
    {
      if (handler_ && !handler_->IsClosing())
      {
        handler_->CloseAllBrowsers(false);
        return false;
      }
      return true;
    }

    CefSize GetPreferredSize(CefRefPtr<CefView> view) override
    {
      return CefSize(1280, 840);
    }

    cef_show_state_t GetInitialShowState(CefRefPtr<CefWindow> window) override
    {
      return initial_show_state_;
    }

    cef_runtime_style_t GetWindowRuntimeStyle() override
    {
      return runtime_style_;
    }

  private:
    CefRefPtr<CefBrowserView> shell_view_;
    CefRefPtr<SimpleHandler> handler_;
    std::string initial_url_;
    const cef_runtime_style_t runtime_style_;
    const cef_show_state_t initial_show_state_;

    IMPLEMENT_REFCOUNTING(SimpleWindowDelegate);
  };

} // namespace

SimpleApp::SimpleApp() = default;

void SimpleApp::OnBeforeCommandLineProcessing(
    const CefString &process_type,
    CefRefPtr<CefCommandLine> command_line)
{
  command_line->AppendSwitch("allow-file-access-from-files");
  command_line->AppendSwitch("disable-web-security");
  command_line->AppendSwitch("disable-async-dns");
}

void SimpleApp::OnContextInitialized()
{
  CEF_REQUIRE_UI_THREAD();

  CefRefPtr<CefCommandLine> command_line =
      CefCommandLine::GetGlobalCommandLine();

  bool use_alloy_style = true;
  cef_runtime_style_t runtime_style = CEF_RUNTIME_STYLE_ALLOY;

  CefRefPtr<SimpleHandler> handler(new SimpleHandler(use_alloy_style));
  CefBrowserSettings browser_settings;

  std::string url = command_line->GetSwitchValue("url");
  if (url.empty())
  {
    url = IsFirstLaunch() ? "chile://welcome" : "chile://home";
  }

  CefRefPtr<CefBrowserView> shell_view = CefBrowserView::CreateBrowserView(
      handler, "file:///C:/Users/Penn/Desktop/Chile/chile_ui/shell.html",
      browser_settings, nullptr, nullptr,
      new SimpleBrowserViewDelegate(runtime_style, true));

  CefWindow::CreateTopLevelWindow(new SimpleWindowDelegate(
      shell_view, handler, url, runtime_style, CEF_SHOW_STATE_NORMAL));
}

CefRefPtr<CefClient> SimpleApp::GetDefaultClient()
{
  return SimpleHandler::GetInstance();
}

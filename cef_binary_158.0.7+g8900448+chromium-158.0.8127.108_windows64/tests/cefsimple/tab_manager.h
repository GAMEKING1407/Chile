#ifndef CHILE_TAB_MANAGER_H_
#define CHILE_TAB_MANAGER_H_

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

#include "include/cef_browser.h"
#include "include/cef_parser.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_window.h"
#include "include/wrapper/cef_helpers.h"

namespace chile_tabs
{

    struct Tab
    {
        int id;
        CefRefPtr<CefBrowserView> view;
        std::string title = "New Tab";
        std::string url = "chile://home";
    };

    class TabManager
    {
    public:
        static TabManager &Get()
        {
            static TabManager instance;
            return instance;
        }

        void Init(CefRefPtr<CefWindow> window,
                  CefRefPtr<CefBrowserView> shell_view,
                  CefRefPtr<CefClient> client,
                  CefRefPtr<CefBrowserViewDelegate> view_delegate)
        {
            window_ = window;
            shell_view_ = shell_view;
            client_ = client;
            view_delegate_ = view_delegate;

            CefBoxLayoutSettings settings;
            settings.horizontal = false;
            settings.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
            settings.between_child_spacing = 0;
            box_layout_ = window_->SetToBoxLayout(settings);

            window_->AddChildView(shell_view_);
            box_layout_->SetFlexForView(shell_view_, 0);
        }

        void CreateTab(const std::string &url = "chile://home")
        {
            if (!window_ || !client_)
                return;

            CefBrowserSettings settings;
            CefRefPtr<CefBrowserView> view = CefBrowserView::CreateBrowserView(
                client_, url, settings, nullptr, nullptr, view_delegate_);

            int id = next_id_++;
            tabs_.push_back({id, view, "New Tab", url});
            window_->AddChildView(view);
            if (box_layout_)
            {
                box_layout_->SetFlexForView(view, 1);
            }
            SwitchTab(id);
        }

        void SwitchTab(int id)
        {
            active_id_ = id;
            Layout();
            BroadcastState();
        }

        void NextTab()
        {
            if (tabs_.size() < 2)
                return;
            for (size_t i = 0; i < tabs_.size(); ++i)
            {
                if (tabs_[i].id == active_id_)
                {
                    SwitchTab(tabs_[(i + 1) % tabs_.size()].id);
                    return;
                }
            }
        }

        void CloseTab(int id)
        {
            auto it = std::find_if(tabs_.begin(), tabs_.end(),
                                   [id](const Tab &t)
                                   { return t.id == id; });
            if (it == tabs_.end())
                return;

            CefRefPtr<CefBrowserView> view = it->view;
            bool was_active = (it->id == active_id_);
            tabs_.erase(it);

            if (tabs_.empty())
            {
                if (auto *handler = SimpleHandler::GetInstance())
                {
                    handler->CloseAllBrowsers(true);
                }
                if (window_)
                {
                    window_->Close();
                }
                return;
            }

            if (window_ && view)
            {
                view->SetVisible(false);
                window_->RemoveChildView(view);
            }

            if (was_active)
            {
                SwitchTab(tabs_.back().id);
            }
            else
            {
                BroadcastState();
            }
        }

        void CloseActiveTab()
        {
            if (active_id_ != -1)
                CloseTab(active_id_);
        }

        void CloseBrowserTab(CefRefPtr<CefBrowser> browser)
        {
            for (const auto &t : tabs_)
            {
                if (t.view && t.view->GetBrowser() &&
                    t.view->GetBrowser()->IsSame(browser))
                {
                    CloseTab(t.id);
                    return;
                }
            }
        }

        CefRefPtr<CefBrowser> GetActiveBrowser()
        {
            for (const auto &t : tabs_)
            {
                if (t.id == active_id_ && t.view)
                {
                    return t.view->GetBrowser();
                }
            }
            return nullptr;
        }

        bool IsShellBrowser(CefRefPtr<CefBrowser> browser) const
        {
            if (!browser || !shell_view_ || !shell_view_->GetBrowser())
                return false;
            return shell_view_->GetBrowser()->IsSame(browser);
        }

        void UpdateTitle(CefRefPtr<CefBrowser> browser, const std::string &title)
        {
            for (auto &t : tabs_)
            {
                if (t.view && t.view->GetBrowser() &&
                    t.view->GetBrowser()->IsSame(browser))
                {
                    t.title = title.empty() ? "New Tab" : title;
                    BroadcastState();
                    return;
                }
            }
        }

        void UpdateUrl(CefRefPtr<CefBrowser> browser, const std::string &url)
        {
            for (auto &t : tabs_)
            {
                if (t.view && t.view->GetBrowser() &&
                    t.view->GetBrowser()->IsSame(browser))
                {
                    if (url.find("chile_ui/search.html") != std::string::npos)
                    {
                        t.url = "chile://home";
                    }
                    else if (url.find("chile_ui/results.html") != std::string::npos)
                    {
                        size_t q_pos = url.find('?');
                        t.url = "chile://search" +
                                (q_pos != std::string::npos ? url.substr(q_pos) : "");
                    }
                    else if (url.find("chile_ui/settings.html") != std::string::npos)
                    {
                        t.url = "chile://settings";
                    }
                    else if (url.find("chile_ui/text.html") != std::string::npos)
                    {
                        t.url = "chile://text";
                    }
                    else if (url.find("chile_ui/system.html") != std::string::npos)
                    {
                        t.url = "chile://system";
                    }
                    else if (url.find("chile_ui/changelog.html") != std::string::npos)
                    {
                        t.url = "chile://changelog";
                    }
                    else
                    {
                        t.url = url;
                    }
                    BroadcastState();
                    return;
                }
            }
        }

        void Layout()
        {
            if (!window_)
                return;
            for (auto &t : tabs_)
            {
                if (!t.view)
                    continue;
                bool is_active = (t.id == active_id_);
                t.view->SetVisible(is_active);
                if (is_active)
                {
                    t.view->RequestFocus();
                }
            }
            window_->Layout();
        }

        void BroadcastState()
        {
            if (!shell_view_ || !shell_view_->GetBrowser())
                return;
            CefRefPtr<CefFrame> frame = shell_view_->GetBrowser()->GetMainFrame();
            if (!frame || !frame->IsValid())
                return;

            std::string active_url;
            bool can_back = false;
            bool can_fwd = false;

            std::ostringstream json;
            json << "{\"activeId\":" << active_id_ << ",\"tabs\":[";
            for (size_t i = 0; i < tabs_.size(); ++i)
            {
                if (i > 0)
                    json << ",";
                json << "{\"id\":" << tabs_[i].id << ",\"title\":\""
                     << EscapeJs(tabs_[i].title) << "\"}";
                if (tabs_[i].id == active_id_)
                {
                    active_url = tabs_[i].url;
                    if (tabs_[i].view && tabs_[i].view->GetBrowser())
                    {
                        can_back = tabs_[i].view->GetBrowser()->CanGoBack();
                        can_fwd = tabs_[i].view->GetBrowser()->CanGoForward();
                    }
                }
            }
            json << "],\"activeUrl\":\"" << EscapeJs(active_url)
                 << "\",\"canGoBack\":" << (can_back ? "true" : "false")
                 << ",\"canGoForward\":" << (can_fwd ? "true" : "false") << "}";

            frame->ExecuteJavaScript(
                "window.updateChileTabs && window.updateChileTabs(" + json.str() + ");",
                frame->GetURL(), 0);
        }

    private:
        TabManager() = default;

        static std::string EscapeJs(const std::string &s)
        {
            std::string out;
            for (char c : s)
            {
                if (c == '\\')
                    out += "\\\\";
                else if (c == '"')
                    out += "\\\"";
                else if (c == '\n' || c == '\r')
                    out += ' ';
                else
                    out += c;
            }
            return out;
        }

        CefRefPtr<CefWindow> window_;
        CefRefPtr<CefBoxLayout> box_layout_;
        CefRefPtr<CefBrowserView> shell_view_;
        CefRefPtr<CefClient> client_;
        CefRefPtr<CefBrowserViewDelegate> view_delegate_;
        std::vector<Tab> tabs_;
        int next_id_ = 1;
        int active_id_ = -1;
    };

} // namespace chile_tabs

#endif // CHILE_TAB_MANAGER_H_

#ifndef CHILE_TAB_MANAGER_H_
#define CHILE_TAB_MANAGER_H_

#include <algorithm>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "include/cef_browser.h"
#include "include/cef_parser.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_panel.h"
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
            window_layout_ = window_->SetToBoxLayout(settings);

            window_->AddChildView(shell_view_);
            window_layout_->SetFlexForView(shell_view_, 0);

            content_panel_ = CefPanel::CreatePanel(nullptr);
            CefBoxLayoutSettings content_settings;
            content_settings.horizontal = false;
            content_settings.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
            content_settings.default_flex = 1;
            content_settings.between_child_spacing = 0;
            content_layout_ = content_panel_->SetToBoxLayout(content_settings);
            window_->AddChildView(content_panel_);
            window_layout_->SetFlexForView(content_panel_, 1);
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
            SwitchTab(id);
        }

        void SwitchTab(int id)
        {
            if (!FindTab(id))
                return;
            active_id_ = id;
            active_split_group_ = IsSplitTab(id);
            Layout();
            BroadcastState();
        }

        void SetSplitTabs(const std::vector<int> &ids, int active_id)
        {
            std::vector<int> next_ids;
            for (int id : ids)
            {
                if (!FindTab(id) ||
                    std::find(next_ids.begin(), next_ids.end(), id) != next_ids.end())
                    continue;
                next_ids.push_back(id);
                if (next_ids.size() == 4)
                    break;
            }

            if (next_ids.size() < 2)
                next_ids.clear();
            if (std::find(next_ids.begin(), next_ids.end(), active_id) ==
                next_ids.end())
                active_id = next_ids.empty() ? active_id : next_ids.front();

            split_ids_ = std::move(next_ids);
            active_split_group_ = !split_ids_.empty();
            if (FindTab(active_id))
                active_id_ = active_id;
            Layout();
            BroadcastState();
        }

        void ActivateSplit()
        {
            if (split_ids_.size() < 2)
                return;
            if (!IsSplitTab(active_id_))
                active_id_ = split_ids_.front();
            active_split_group_ = true;
            Layout();
            BroadcastState();
        }

        void ReorderTabs(const std::vector<int> &ordered_ids)
        {
            std::vector<Tab> reordered;
            reordered.reserve(tabs_.size());
            for (int id : ordered_ids)
            {
                auto it = std::find_if(tabs_.begin(), tabs_.end(),
                                       [id](const Tab &tab)
                                       { return tab.id == id; });
                if (it != tabs_.end() &&
                    std::none_of(reordered.begin(), reordered.end(),
                                 [id](const Tab &tab)
                                 { return tab.id == id; }))
                    reordered.push_back(*it);
            }
            for (const auto &tab : tabs_)
            {
                if (std::none_of(reordered.begin(), reordered.end(),
                                 [&tab](const Tab &item)
                                 { return item.id == tab.id; }))
                    reordered.push_back(tab);
            }
            tabs_ = std::move(reordered);
            Layout();
            BroadcastState();
        }

        void ExitSplit()
        {
            split_ids_.clear();
            active_split_group_ = false;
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

            bool was_active = (it->id == active_id_);
            split_ids_.erase(std::remove(split_ids_.begin(), split_ids_.end(), id),
                             split_ids_.end());
            if (split_ids_.size() < 2)
            {
                split_ids_.clear();
                active_split_group_ = false;
            }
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

            if (was_active)
            {
                auto standalone = std::find_if(
                    tabs_.rbegin(), tabs_.rend(),
                    [this](const Tab &tab)
                    { return !IsSplitTab(tab.id); });
                if (active_split_group_ && !split_ids_.empty())
                {
                    active_id_ = split_ids_.front();
                }
                else if (standalone != tabs_.rend())
                {
                    active_id_ = standalone->id;
                    active_split_group_ = false;
                }
                else
                {
                    active_id_ = split_ids_.empty() ? tabs_.back().id : split_ids_.front();
                    active_split_group_ = !split_ids_.empty();
                }
            }
            Layout();
            BroadcastState();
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

        void SetActiveTabForBrowser(CefRefPtr<CefBrowser> browser)
        {
            if (!browser)
                return;
            for (const auto &tab : tabs_)
            {
                if (tab.view && tab.view->GetBrowser() &&
                    tab.view->GetBrowser()->IsSame(browser) &&
                    IsSplitTab(tab.id) &&
                    (tab.id != active_id_ || !active_split_group_))
                {
                    active_id_ = tab.id;
                    active_split_group_ = true;
                    BroadcastState();
                    return;
                }
            }
        }

        bool IsShellBrowser(CefRefPtr<CefBrowser> browser) const
        {
            if (!browser || !shell_view_ || !shell_view_->GetBrowser())
                return false;
            return shell_view_->GetBrowser()->IsSame(browser);
        }

        CefRefPtr<CefFrame> GetShellFrame() const
        {
            if (!shell_view_ || !shell_view_->GetBrowser())
                return nullptr;
            return shell_view_->GetBrowser()->GetMainFrame();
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
                    t.url = url;
                    BroadcastState();
                    return;
                }
            }
        }

        void Layout()
        {
            if (!window_ || !content_panel_)
                return;

            for (const auto &row : rows_)
            {
                if (row)
                    row->RemoveAllChildViews();
            }
            content_panel_->RemoveAllChildViews();
            rows_.clear();

            for (auto &t : tabs_)
            {
                if (t.view)
                    t.view->SetVisible(false);
            }

            std::vector<int> visible_ids =
                active_split_group_ ? split_ids_ : std::vector<int>();
            if (visible_ids.empty() && FindTab(active_id_))
                visible_ids.push_back(active_id_);

            const size_t columns = visible_ids.size() == 3 ? 3 : 2;
            const size_t row_count = visible_ids.size() > columns ? 2 : 1;
            for (size_t row_index = 0; row_index < row_count; ++row_index)
            {
                CefRefPtr<CefPanel> row = CefPanel::CreatePanel(nullptr);
                CefBoxLayoutSettings row_settings;
                row_settings.horizontal = true;
                row_settings.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
                row_settings.default_flex = 1;
                row_settings.between_child_spacing = 0;
                CefRefPtr<CefBoxLayout> row_layout =
                    row->SetToBoxLayout(row_settings);
                rows_.push_back(row);
                content_panel_->AddChildView(row);
                content_layout_->SetFlexForView(row, 1);

                const size_t start = row_index * columns;
                const size_t end = std::min(start + columns, visible_ids.size());
                for (size_t i = start; i < end; ++i)
                {
                    Tab *tab = FindTab(visible_ids[i]);
                    if (!tab || !tab->view)
                        continue;
                    row->AddChildView(tab->view);
                    row_layout->SetFlexForView(tab->view, 1);
                    tab->view->SetVisible(true);
                    if (tab->id == active_id_)
                        tab->view->RequestFocus();
                }
            }

            content_panel_->Layout();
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
            json << "{\"activeId\":" << active_id_
                 << ",\"activeSplit\":"
                 << (active_split_group_ ? "true" : "false") << ",\"tabs\":[";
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
            json << "],\"splitIds\":[";
            for (size_t i = 0; i < split_ids_.size(); ++i)
            {
                if (i > 0)
                    json << ",";
                json << split_ids_[i];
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

        Tab *FindTab(int id)
        {
            auto it = std::find_if(tabs_.begin(), tabs_.end(),
                                   [id](const Tab &tab)
                                   { return tab.id == id; });
            return it == tabs_.end() ? nullptr : &*it;
        }

        bool IsSplitTab(int id) const
        {
            return std::find(split_ids_.begin(), split_ids_.end(), id) !=
                   split_ids_.end();
        }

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
        CefRefPtr<CefBoxLayout> window_layout_;
        CefRefPtr<CefPanel> content_panel_;
        CefRefPtr<CefBoxLayout> content_layout_;
        std::vector<CefRefPtr<CefPanel>> rows_;
        CefRefPtr<CefBrowserView> shell_view_;
        CefRefPtr<CefClient> client_;
        CefRefPtr<CefBrowserViewDelegate> view_delegate_;
        std::vector<Tab> tabs_;
        std::vector<int> split_ids_;
        int next_id_ = 1;
        int active_id_ = -1;
        bool active_split_group_ = false;
    };

} // namespace chile_tabs

#endif // CHILE_TAB_MANAGER_H_

#ifndef CHILE_AD_BLOCKER_H_
#define CHILE_AD_BLOCKER_H_

#include <atomic>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace chile_adblock
{

    class AdBlocker
    {
    public:
        static AdBlocker &Get()
        {
            static AdBlocker instance;
            return instance;
        }

        bool IsEnabled() const { return enabled_.load(); }
        void SetEnabled(bool enabled) { enabled_.store(enabled); }
        int BlockedCount() const { return blocked_count_.load(); }
        size_t RuleCount()
        {
            std::lock_guard<std::mutex> lock(mutex_);
            return patterns_.size();
        }

        void ReloadRules()
        {
            std::vector<std::string> loaded;
            std::ifstream in(
                "C:/Users/Penn/Desktop/Chile/chile_ui/json/ad_blocker.json");
            if (in.is_open())
            {
                std::stringstream buf;
                buf << in.rdbuf();
                std::string content = buf.str();

                // Extract quoted strings from the JSON array
                size_t pos = 0;
                while ((pos = content.find('"', pos)) != std::string::npos)
                {
                    size_t end = content.find('"', pos + 1);
                    if (end == std::string::npos)
                        break;
                    std::string item = content.substr(pos + 1, end - pos - 1);
                    if (!item.empty())
                    {
                        loaded.push_back(item);
                    }
                    pos = end + 1;
                }
            }

            if (loaded.empty())
            {
                loaded = {"doubleclick.net", "googlesyndication.com",
                          "googleadservices.com", "google-analytics.com",
                          "googletagmanager.com", "amazon-adsystem.com",
                          "adnxs.com", "criteo.com",
                          "taboola.com", "outbrain.com",
                          "scorecardresearch.com", "/pagead/"};
            }

            std::lock_guard<std::mutex> lock(mutex_);
            patterns_ = std::move(loaded);
        }

        bool ShouldBlock(const std::string &url)
        {
            if (!enabled_.load())
                return false;

            if (url.rfind("file://", 0) == 0 || url.rfind("chile://", 0) == 0 ||
                url.rfind("data:", 0) == 0)
            {
                return false;
            }

            std::lock_guard<std::mutex> lock(mutex_);
            for (const auto &pattern : patterns_)
            {
                if (url.find(pattern) != std::string::npos)
                {
                    blocked_count_.fetch_add(1);
                    return true;
                }
            }
            return false;
        }

    private:
        AdBlocker() { ReloadRules(); }

        std::atomic<bool> enabled_{true};
        std::atomic<int> blocked_count_{0};
        std::mutex mutex_;
        std::vector<std::string> patterns_;
    };

} // namespace chile_adblock

#endif // CHILE_AD_BLOCKER_H_

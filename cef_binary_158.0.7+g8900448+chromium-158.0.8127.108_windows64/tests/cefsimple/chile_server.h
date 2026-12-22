#ifndef CHILE_SERVER_H_
#define CHILE_SERVER_H_

#include <cctype>
#include <string>
#include "include/cef_browser.h"
#include "include/cef_parser.h"
#include "include/cef_urlrequest.h"
#include "include/wrapper/cef_helpers.h"

namespace chile_server
{

  class SearchRequestClient : public CefURLRequestClient
  {
  public:
    SearchRequestClient(CefRefPtr<CefFrame> frame, const std::string &query)
        : frame_(frame), query_(query) {}

    void OnRequestComplete(CefRefPtr<CefURLRequest> request) override
    {
      CEF_REQUIRE_UI_THREAD();
      if (!frame_ || !frame_->IsValid())
        return;

      if (request->GetRequestStatus() != UR_SUCCESS || data_.empty())
      {
        frame_->ExecuteJavaScript(
            "window.onChileSearchError && window.onChileSearchError('Error " +
                std::to_string(request->GetRequestError()) + " on " +
                request->GetRequest()->GetURL().ToString() + "');",
            frame_->GetURL(), 0);
        return;
      }

      std::string safe_b64 = CefBase64Encode(data_.data(), data_.size());
      frame_->ExecuteJavaScript(
          "if (window.onChileWebHtml) {"
          "  const bytes = Uint8Array.from(atob('" +
              safe_b64 +
              "'), c => c.charCodeAt(0));"
              "  window.onChileWebHtml(new TextDecoder('utf-8').decode(bytes));"
              "}",
          frame_->GetURL(), 0);
    }

    void OnDownloadData(CefRefPtr<CefURLRequest> request,
                        const void *data,
                        size_t data_length) override
    {
      data_.append(static_cast<const char *>(data), data_length);
    }

    void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
    void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
    bool GetAuthCredentials(bool, const CefString &, int, const CefString &,
                            const CefString &,
                            CefRefPtr<CefAuthCallback>) override
    {
      return false;
    }

  private:
    CefRefPtr<CefFrame> frame_;
    std::string query_;
    std::string data_;
    IMPLEMENT_REFCOUNTING(SearchRequestClient);
  };

  class ImageSearchRequestClient : public CefURLRequestClient
  {
  public:
    ImageSearchRequestClient(CefRefPtr<CefFrame> frame,
                             const std::string &query)
        : frame_(frame), query_(query) {}

    static std::string ExtractVqd(const std::string &html)
    {
      const char *prefixes[] = {"vqd='", "vqd=\"", "vqd="};
      for (const char *prefix : prefixes)
      {
        size_t pos = html.find(prefix);
        if (pos == std::string::npos)
          continue;
        pos += std::char_traits<char>::length(prefix);
        while (pos < html.size() &&
               (html[pos] == ' ' || html[pos] == '"' || html[pos] == '\''))
          pos++;
        size_t end = pos;
        while (end < html.size() &&
               html[end] != '&' && html[end] != '"' &&
               html[end] != '\'' && html[end] != ' ')
          end++;
        if (end > pos)
          return html.substr(pos, end - pos);
      }

      size_t pos = html.find("\"vqd\"");
      if (pos != std::string::npos)
      {
        pos = html.find(':', pos);
        if (pos != std::string::npos)
        {
          pos++;
          while (pos < html.size() &&
                 (html[pos] == ' ' || html[pos] == '"'))
            pos++;
          size_t end = pos;
          while (end < html.size() && html[end] != '"')
            end++;
          if (end > pos)
            return html.substr(pos, end - pos);
        }
      }
      return "";
    }

    void OnRequestComplete(CefRefPtr<CefURLRequest> request) override
    {
      CEF_REQUIRE_UI_THREAD();
      if (!frame_ || !frame_->IsValid())
        return;

      if (!requesting_results_)
      {
        if (request->GetRequestStatus() == UR_SUCCESS)
        {
          std::string vqd = ExtractVqd(data_);
          if (!vqd.empty())
          {
            requesting_results_ = true;
            data_.clear();

            std::string encoded_query = CefURIEncode(query_, false).ToString();
            std::string encoded_vqd = CefURIEncode(vqd, false).ToString();
            CefRefPtr<CefRequest> req = CefRequest::Create();
            req->SetURL(
                "https://duckduckgo.com/i.js?l=us-en&o=json&q=" +
                encoded_query + "&vqd=" + encoded_vqd +
                "&f=%2C%2C%2C%2C");
            req->SetMethod("GET");

            CefRequest::HeaderMap headers;
            headers.emplace(
                "User-Agent",
                "Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
                "AppleWebKit/537.36 (KHTML, like Gecko) "
                "Chrome/130.0.0.0 Safari/537.36");
            headers.emplace("Referer",
                            "https://duckduckgo.com/");
            headers.emplace("Accept", "application/json");
            req->SetHeaderMap(headers);

            CefURLRequest::Create(req, this, nullptr);
            return;
          }
        }

        ExecuteEmptyResult();
        return;
      }

      if (request->GetRequestStatus() != UR_SUCCESS || data_.empty())
      {
        ExecuteEmptyResult();
        return;
      }

      std::string safe_b64 = CefBase64Encode(data_.data(), data_.size());
      frame_->ExecuteJavaScript(
          "if (window.onChileImageJson) {"
          "  const bytes = Uint8Array.from(atob('" + safe_b64 +
          "'), c => c.charCodeAt(0));"
          "  window.onChileImageJson(new TextDecoder('utf-8').decode(bytes));"
          "}",
          frame_->GetURL(), 0);
    }

    void ExecuteEmptyResult()
    {
      frame_->ExecuteJavaScript(
          "if (window.onChileImageJson) "
          "window.onChileImageJson('{\"results\":[]}');",
          frame_->GetURL(), 0);
    }

    void OnDownloadData(CefRefPtr<CefURLRequest> request,
                        const void *data,
                        size_t data_length) override
    {
      data_.append(static_cast<const char *>(data), data_length);
    }

    void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
    void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
    bool GetAuthCredentials(bool, const CefString &, int, const CefString &,
                            const CefString &,
                            CefRefPtr<CefAuthCallback>) override
    {
      return false;
    }

  private:
    CefRefPtr<CefFrame> frame_;
    std::string query_;
    std::string data_;
    bool requesting_results_ = false;
    IMPLEMENT_REFCOUNTING(ImageSearchRequestClient);
  };

  inline void FetchSearchResults(CefRefPtr<CefFrame> frame,
                                 const std::string &query)
  {
    std::string encoded = CefURIEncode(query, false).ToString();
    std::string ddg_base = "https://html."
                           "duckduckgo.com/html/?q=";
    CefRefPtr<CefRequest> req = CefRequest::Create();
    req->SetURL(ddg_base + encoded);
    req->SetMethod("GET");

    CefRequest::HeaderMap headers;
    headers.emplace(
        "User-Agent",
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
        "(KHTML, like Gecko) Chrome/130.0.0.0 Safari/537.36");
    headers.emplace("Accept-Language", "en-US,en;q=0.9");
    req->SetHeaderMap(headers);

    CefURLRequest::Create(req, new SearchRequestClient(frame, query), nullptr);
  }

  inline void FetchImageSearchResults(CefRefPtr<CefFrame> frame,
                                      const std::string &query)
  {
    std::string encoded = CefURIEncode(query, false).ToString();
    CefRefPtr<CefRequest> req = CefRequest::Create();
    req->SetURL("https://duckduckgo.com/?q=" + encoded +
                "&iax=images&ia=images");
    req->SetMethod("GET");

    CefRequest::HeaderMap headers;
    headers.emplace(
        "User-Agent",
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
        "AppleWebKit/537.36 (KHTML, like Gecko) "
        "Chrome/130.0.0.0 Safari/537.36");
    headers.emplace("Accept-Language", "en-US,en;q=0.9");
    req->SetHeaderMap(headers);

    CefURLRequest::Create(req, new ImageSearchRequestClient(frame, query),
                          nullptr);
  }

  class WeatherRequestClient : public CefURLRequestClient
  {
  public:
    WeatherRequestClient(CefRefPtr<CefFrame> frame, bool is_geo_step)
        : frame_(frame), is_geo_step_(is_geo_step) {}

    void OnRequestComplete(CefRefPtr<CefURLRequest> request) override
    {
      CEF_REQUIRE_UI_THREAD();
      if (!frame_ || !frame_->IsValid() ||
          request->GetRequestStatus() != UR_SUCCESS || data_.empty())
      {
        return;
      }

      if (is_geo_step_)
      {
        auto extract = [&](const std::string &key) -> std::string
        {
          size_t pos = data_.find("\"" + key + "\"");
          if (pos == std::string::npos)
            return "";
          pos = data_.find(':', pos);
          if (pos == std::string::npos)
            return "";
          pos++;
          while (pos < data_.size() &&
                 (data_[pos] == ' ' || data_[pos] == '"' || data_[pos] == '\t'))
          {
            pos++;
          }
          size_t end = pos;
          while (end < data_.size() &&
                 (std::isdigit(static_cast<unsigned char>(data_[end])) ||
                  data_[end] == '.' || data_[end] == '-'))
          {
            end++;
          }
          return data_.substr(pos, end - pos);
        };

        std::string lat = extract("latitude");
        std::string lon = extract("longitude");
        if (!lat.empty() && !lon.empty())
        {
          std::string om_base = "https://" "api.open-meteo.com" "/v1/forecast";
          CefRefPtr<CefRequest> req = CefRequest::Create();
          req->SetURL(
              om_base + "?latitude=" + lat +
              "&longitude=" + lon +
              "&current=temperature_2m,apparent_temperature,relative_humidity_2m,wind_speed_10m,weather_code"
              "&daily=weather_code,temperature_2m_max,temperature_2m_min"
              "&temperature_unit=fahrenheit&wind_speed_unit=mph&forecast_days=5&timezone=auto");
          req->SetMethod("GET");
          CefRequest::HeaderMap headers;
          headers.emplace("User-Agent", "ChileBrowser/1.0");
          req->SetHeaderMap(headers);
          CefURLRequest::Create(req, new WeatherRequestClient(frame_, false),
                                nullptr);
        }
        return;
      }

      std::string safe_b64 = CefBase64Encode(data_.data(), data_.size());
      frame_->ExecuteJavaScript(
          "window.onChileWeather && window.onChileWeather(atob('" + safe_b64 +
              "'));",
          frame_->GetURL(), 0);
    }

    void OnDownloadData(CefRefPtr<CefURLRequest> request,
                        const void *data,
                        size_t data_length) override
    {
      data_.append(static_cast<const char *>(data), data_length);
    }

    void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
    void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
    bool GetAuthCredentials(bool, const CefString &, int, const CefString &,
                            const CefString &,
                            CefRefPtr<CefAuthCallback>) override
    {
      return false;
    }

  private:
    CefRefPtr<CefFrame> frame_;
    bool is_geo_step_;
    std::string data_;
    IMPLEMENT_REFCOUNTING(WeatherRequestClient);
  };

  inline void FetchWeather(CefRefPtr<CefFrame> frame)
  {
    std::string geo_url = "https://get."
                          "geojs.io/v1/ip/geo.json";
    CefRefPtr<CefRequest> req = CefRequest::Create();
    req->SetURL(geo_url);
    req->SetMethod("GET");
    CefRequest::HeaderMap headers;
    headers.emplace("User-Agent", "ChileBrowser/1.0");
    req->SetHeaderMap(headers);
    CefURLRequest::Create(req, new WeatherRequestClient(frame, true), nullptr);
  }

} // namespace chile_server

#endif // CHILE_SERVER_H_


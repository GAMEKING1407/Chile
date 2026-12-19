const params = new URLSearchParams(window.location.search);
const query = (params.get("q") || "").trim();
const input = document.getElementById("resultsInput");
const resultsDiv = document.getElementById("results");
const metaText = document.getElementById("metaText");

input.value = query;
if (query) {
    document.title = `${query} — Chile`;
    metaText.textContent = `Searching Chile for "${query}"...`;
}

export { query };

function sanitizeUrl(rawUrl) {
    try {
        const parsed = new URL(rawUrl, window.location.href);
        const allowed = ["http:", "https:", "file:"];
        return allowed.includes(parsed.protocol) ? parsed.href : null;
    } catch {
        return null;
    }
}


document
    .getElementById("resultsSearchForm")
    .addEventListener("submit", (e) => {
        e.preventDefault();

        const search = input.value.trim();

        if (!search || search.length > 500) return;

        const dest = window.resolveChileQuery(search);

        if (typeof dest !== "string") return;

        const safeDest = sanitizeUrl(
            new URL(dest, window.location.origin).href
        );

        if (safeDest) {
            window.location.assign(safeDest);
        }
    });

function unwrapUrl(rawHref) {
    try {
        const full = rawHref.startsWith("//")
            ? "https:" + rawHref
            : rawHref;

        const parsed = new URL(full, "https://duckduckgo.com");

        if (parsed.hostname === "duckduckgo.com" &&
            parsed.searchParams.has("uddg")) {
            return sanitizeUrl(parsed.searchParams.get("uddg"));
        }

        return sanitizeUrl(parsed.href);
    } catch {
        return null;
    }
}

window.onChileWebHtml = function (htmlText) {
    try {
        const doc = new DOMParser().parseFromString(
            htmlText,
            "text/html"
        );

        const blocks = doc.querySelectorAll(".result");
        const items = [];

        blocks.forEach((block) => {
            const linkEl = block.querySelector("a.result__a");
            const snipEl = block.querySelector(".result__snippet");

            if (!linkEl) return;

            const realUrl = unwrapUrl(
                linkEl.getAttribute("href") || ""
            );

            const title = linkEl.textContent.trim();
            const snippet = snipEl
                ? snipEl.textContent.trim()
                : "";

            if (!realUrl || !title) return;

            items.push({
                title,
                url: realUrl,
                snippet
            });
        });

        resultsDiv.replaceChildren();

        if (!items.length) {
            metaText.textContent =
                `No web results found for "${query}".`;
            return;
        }

        metaText.textContent =
            `Showing ${items.length} results for "${query}"`;

        items.forEach((item) => {
            const url = new URL(item.url);

            const card = document.createElement("div");
            card.className = "card";

            const siteRow = document.createElement("div");
            siteRow.className = "site-row";

            const favicon = document.createElement("img");
            favicon.alt = "";
            favicon.src = `${url.origin}/favicon.ico`;
            favicon.onerror = () => favicon.remove();

            const domain = document.createElement("div");
            domain.className = "url";
            domain.textContent = url.hostname.replace(/^www\./, "");

            siteRow.append(favicon, domain);

            const title = document.createElement("a");
            title.className = "title";
            title.href = item.url;
            title.textContent = item.title;
            title.rel = "noopener noreferrer";

            const snippet = document.createElement("div");
            snippet.className = "snippet";
            snippet.textContent = item.snippet;

            card.append(siteRow, title, snippet);
            resultsDiv.appendChild(card);
        });

    } catch (err) {
        console.error("Chile search parsing error:", err);

        metaText.textContent =
            `Could not parse web results for "${query}".`;
    }
};

window.onChileSearchError = function (msg) {
    metaText.textContent = `Search error for "${query}" (${msg}).`;
};
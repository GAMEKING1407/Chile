import { evaluateInstantAnswer } from "./calculator.js";

const params = new URLSearchParams(window.location.search);
const query = (params.get("q") || "").trim();
const input = document.getElementById("resultsInput");
const resultsDiv = document.getElementById("results");
const metaText = document.getElementById("metaText");
const searchTabs = document.getElementById("searchTabs");

input.value = query;
if (query) {
    document.title = `${query} - Chile`;
    metaText.textContent = `Searching Chile for "${query}"...`;
}

export { query };

let activeMode = new URLSearchParams(window.location.search).get("type") === "images"
    ? "images"
    : "web";
let webItems = null;
let imageItems = null;

function setActiveMode(mode, updateUrl = true) {
    activeMode = mode === "images" ? "images" : "web";
    searchTabs?.querySelectorAll(".search-tab").forEach((tab) => {
        tab.classList.toggle("active", tab.dataset.mode === activeMode);
    });

    if (updateUrl) {
        const url = new URL(window.location.href);
        if (activeMode === "images") {
            url.searchParams.set("type", "images");
        } else {
            url.searchParams.delete("type");
        }
        history.replaceState(null, "", url);
    }

    if (activeMode === "images") {
        renderImageResults();
    } else {
        renderWebResults();
    }
}

searchTabs?.querySelectorAll(".search-tab").forEach((tab) => {
    tab.addEventListener("click", () => setActiveMode(tab.dataset.mode));
});

setActiveMode(activeMode, false);

function sanitizeUrl(rawUrl) {
    try {
        const parsed = new URL(rawUrl, window.location.href);
        const allowed = ["http:", "https:", "file:"];
        if (allowed.includes(parsed.protocol)) return parsed.href;
        if (parsed.protocol === "chile:" && parsed.hostname) return parsed.href;
        return null;
    } catch {
        return null;
    }
}

document
.getElementById("resultsSearchForm")
.addEventListener("submit", async (e) => {
    e.preventDefault();
    
    const search = input.value.trim();
    
    if (!search || search.length > 500) return;
    
    let dest = await window.resolveChileQuery(search);
    
    if (typeof dest !== "string") return;

    if (dest.startsWith("results.html?q=") && activeMode === "images") {
        dest += "&type=images";
    }
    
    const safeDest = sanitizeUrl(dest);
    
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
        
        if (
            parsed.pathname.includes("/y.js") ||
            parsed.searchParams.has("ad_provider") ||
            parsed.searchParams.has("ad_domain")
        ) {
            return null;
        }
        
        if (
            (parsed.hostname === "duckduckgo.com" ||
                parsed.hostname.endsWith(".duckduckgo.com")) &&
                parsed.searchParams.has("uddg")
            ) {
                return sanitizeUrl(parsed.searchParams.get("uddg"));
            }
            
            return sanitizeUrl(parsed.href);
        } catch {
            return null;
        }
    }
    
function renderInstantCard(instant) {
    if (!instant) return null;
    
    const card = document.createElement("div");
    card.className = "card instant-card";
    card.style.borderLeft = "4px solid #c81e1e";
    
    const label = document.createElement("div");
    label.className = "url";
    label.style.textTransform = "uppercase";
    label.style.letterSpacing = "0.04em";
    label.textContent = instant.label;
    
    const expr = document.createElement("div");
    expr.className = "snippet";
    expr.style.marginTop = "4px";
    expr.textContent = instant.input;
    
    const answerRow = document.createElement("div");
    answerRow.style.display = "flex";
    answerRow.style.alignItems = "center";
    answerRow.style.justifyContent = "space-between";
    answerRow.style.marginTop = "4px";
    
    const answer = document.createElement("div");
    answer.className = "title";
    answer.style.fontSize = "24px";
    answer.style.fontWeight = "700";
    answer.style.textDecoration = "none";
    answer.style.cursor = "default";
    answer.textContent = instant.answer;
    
    const copyBtn = document.createElement("button");
    copyBtn.type = "button";
    copyBtn.textContent = "Copy";
    copyBtn.style.cssText = "padding:4px 10px;border-radius:8px;border:1px solid rgba(128,128,128,0.25);background:transparent;color:inherit;cursor:pointer;font-size:12px;";
    copyBtn.onclick = () => {
        if (navigator.clipboard && window.isSecureContext) {
            navigator.clipboard.writeText(instant.answer).then(() => {
                copyBtn.textContent = "Copied!";
                setTimeout(() => (copyBtn.textContent = "Copy"), 1200);
            }).catch(() => {
                copyBtn.textContent = "Copy";
            });
        }
    };
    
    answerRow.append(answer, copyBtn);
    card.append(label, expr, answerRow);
    return card;
}

function renderWebResults() {
    resultsDiv.classList.remove("image-mode");

    if (webItems === null) {
        metaText.textContent = `Searching Chile for "${query}"...`;
        resultsDiv.replaceChildren();
        return;
    }

    resultsDiv.replaceChildren();

    const topInstant = renderInstantCard(evaluateInstantAnswer(query));
    if (topInstant) {
        resultsDiv.appendChild(topInstant);
    }

    if (!webItems.length && !topInstant) {
        metaText.textContent = `No web results found for "${query}".`;
        return;
    }

    metaText.textContent =
        webItems.length
            ? `Showing ${webItems.length} site results for "${query}"`
            : `Showing an instant answer for "${query}"`;

    webItems.forEach((item) => {
        let url;
        try {
            url = new URL(item.url);
        } catch {
            return;
        }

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
        title.target =
            localStorage.getItem("chile-open-results-new-tab") === "true"
                ? "_blank"
                : "_self";

        const snippet = document.createElement("div");
        snippet.className = "snippet";
        snippet.textContent = item.snippet;
        card.append(siteRow, title, snippet);
        resultsDiv.appendChild(card);
    });
}

function renderImageResults() {
    resultsDiv.classList.add("image-mode");

    if (imageItems === null) {
        metaText.textContent = `Searching images for "${query}"...`;
        resultsDiv.replaceChildren();
        return;
    }

    resultsDiv.replaceChildren();

    if (!imageItems.length) {
        metaText.textContent = `No image results found for "${query}".`;
        return;
    }

    metaText.textContent = `Showing ${imageItems.length} image results for "${query}"`;

    imageItems.forEach((item) => {
        if (!sanitizeUrl(item.imageUrl) || !sanitizeUrl(item.sourceUrl)) return;

        const card = document.createElement("article");
        card.className = "card image-result";

        const imageLink = document.createElement("a");
        imageLink.className = "image-result-link";
        imageLink.href = item.imageUrl;
        imageLink.target =
            localStorage.getItem("chile-open-results-new-tab") === "true"
                ? "_blank"
                : "_self";
        imageLink.rel = "noopener noreferrer";

        const image = document.createElement("img");
        image.src = item.thumbnailUrl || item.imageUrl;
        image.alt = item.title || `Image result for ${query}`;
        image.loading = "lazy";
        image.referrerPolicy = "no-referrer";
        image.onerror = () => card.remove();
        imageLink.append(image);

        const title = document.createElement("a");
        title.className = "image-result-title";
        title.href = item.sourceUrl;
        title.textContent = item.title || item.sourceUrl;
        title.title = item.title || item.sourceUrl;
        title.target =
            localStorage.getItem("chile-open-results-new-tab") === "true"
                ? "_blank"
                : "_self";
        title.rel = "noopener noreferrer";

        card.append(imageLink, title);
        resultsDiv.appendChild(card);
    });
}

window.onChileWebHtml = function (htmlText) {
    try {
        const doc = new DOMParser().parseFromString(htmlText, "text/html");
        const blocks = doc.querySelectorAll(".result");
        const items = [];

        blocks.forEach((block) => {
            if (block.classList.contains("result--ad")) return;

            const linkEl = block.querySelector("a.result__a");
            const snipEl = block.querySelector(".result__snippet");
            if (!linkEl) return;

            const realUrl = unwrapUrl(linkEl.getAttribute("href") || "");
            const title = linkEl.textContent.trim();
            const snippet = snipEl
                ? snipEl.textContent.trim().replace(/\[\d+\]|\[nb \d+\]/g, "")
                : "";

            if (!realUrl || !title) return;
            items.push({ title, url: realUrl, snippet });
        });

        webItems = items;
        if (activeMode === "web") renderWebResults();
    } catch (err) {
        console.error("Chile search parsing error:", err);
        webItems = [];
        if (activeMode === "web") {
            metaText.textContent = `Could not parse web results for "${query}".`;
        }
    }
};

window.onChileImageJson = function (jsonText) {
    try {
        const parsed = JSON.parse(jsonText);
        const items = Array.isArray(parsed.results)
            ? parsed.results.map((item) => ({
                imageUrl: typeof item.image === "string" ? item.image : "",
                thumbnailUrl: typeof item.thumbnail === "string" ? item.thumbnail : "",
                sourceUrl: typeof item.url === "string" ? item.url : "",
                title: typeof item.title === "string" ? item.title : "",
            })).filter((item) => item.imageUrl)
            : [];

        imageItems = items;
        if (activeMode === "images") renderImageResults();
    } catch (err) {
        console.error("Chile image search parsing error:", err);
        imageItems = [];
        if (activeMode === "images") {
            metaText.textContent = `Could not parse image results for "${query}".`;
        }
    }
};

window.onChileSearchError = function (msg) {
    metaText.textContent = `Search error for "${query}" (${msg}).`;
};
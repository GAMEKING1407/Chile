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
    
    function formatNumber(n) {
        if (!Number.isFinite(n)) return null;
        if (Math.abs(n - Math.round(n)) < 1e-9 && Math.abs(n) < 1e15) {
            return String(Math.round(n));
        }
        return String(parseFloat(n.toFixed(6)));
    }
    
    function evaluateUnitConversion(q) {
        const match = q.match(/^(-?\d+(?:\.\d+)?)\s*([a-zA-Z°]+)\s+(?:to|in)\s+([a-zA-Z°]+)$/i);
        if (!match) return null;
        
        const val = parseFloat(match[1]);
        const rawFrom = match[2].toLowerCase().replace("°", "");
        const rawTo = match[3].toLowerCase().replace("°", "");
        
        const aliases = {
            c: "C", celsius: "C", f: "F", fahrenheit: "F", k: "K", kelvin: "K",
            m: "m", meter: "m", meters: "m", km: "km", kilometer: "km", kilometers: "km",
            cm: "cm", centimeter: "cm", centimeters: "cm", mm: "mm", millimeter: "mm", millimeters: "mm",
            mi: "mi", mile: "mi", miles: "mi", ft: "ft", foot: "ft", feet: "ft",
            in: "in", inch: "in", inches: "in", yd: "yd", yard: "yd", yards: "yd",
            kg: "kg", kilogram: "kg", kilograms: "kg", g: "g", gram: "g", grams: "g",
            lb: "lb", lbs: "lb", pound: "lb", pounds: "lb", oz: "oz", ounce: "oz", ounces: "oz",
            b: "B", byte: "B", bytes: "B", kb: "KB", mb: "MB", gb: "GB", tb: "TB"
        };
        
        const u1 = aliases[rawFrom];
        const u2 = aliases[rawTo];
        if (!u1 || !u2 || u1 === u2) return null;
        
        if (["C", "F", "K"].includes(u1) && ["C", "F", "K"].includes(u2)) {
            const c = u1 === "C" ? val : u1 === "F" ? ((val - 32) * 5) / 9 : val - 273.15;
            const out = u2 === "C" ? c : u2 === "F" ? (c * 9) / 5 + 32 : c + 273.15;
            return {
                label: "Temperature Conversion",
                input: `${formatNumber(val)} °${u1}`,
                answer: `${formatNumber(out)} °${u2}`
            };
        }
        
        const table = {
            m: [0, 1], km: [0, 1000], cm: [0, 0.01], mm: [0, 0.001],
            mi: [0, 1609.344], ft: [0, 0.3048], in: [0, 0.0254], yd: [0, 0.9144],
            kg: [1, 1], g: [1, 0.001], lb: [1, 0.45359237], oz: [1, 0.028349523],
            B: [2, 1], KB: [2, 1024], MB: [2, 1048576], GB: [2, 1073741824], TB: [2, 1099511627776]
        };
        
        if (table[u1] && table[u2] && table[u1][0] === table[u2][0]) {
            const out = (val * table[u1][1]) / table[u2][1];
            return {
                label: "Unit Conversion",
                input: `${formatNumber(val)} ${u1}`,
                answer: `${formatNumber(out)} ${u2}`
            };
        }
        return null;
    }
    
    function evaluateInstantAnswer(rawQuery) {
        const q = rawQuery.trim().replace(/=$/, "").trim();
        if (!q) return null;
        
        const unitRes = evaluateUnitConversion(q);
        if (unitRes) return unitRes;
        
        if (!/[+\-*/%^()]|\b(?:sqrt|sin|cos|tan|log|ln|abs|pi|e)\b/i.test(q)) {
            return null;
        }
        
        const sanitized = q
        .replace(/\^/g, "**")
        .replace(/\bpi\b/gi, "Math.PI")
        .replace(/\be\b/gi, "Math.E")
        .replace(/\b(sqrt|sin|cos|tan|abs|log)\b/gi, (_, fn) =>
            fn.toLowerCase() === "log" ? "Math.log10" : `Math.${fn.toLowerCase()}`
    )
    .replace(/\bln\b/gi, "Math.log");
    
    const stripped = sanitized.replace(/Math\.(PI|E|sqrt|sin|cos|tan|abs|log10|log)/g, "");
    if (/[^0-9+\-*/%.()\s]/.test(stripped)) return null;
    
    try {
        const result = Function(`"use strict"; return (${sanitized});`)();
        const formatted = formatNumber(result);
        if (formatted && formatted !== q) {
            return {
                label: "Calculator",
                input: `${q} =`,
                answer: formatted
            };
        }
    } catch {
        return null;
    }
    return null;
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

const instantCard = renderInstantCard(evaluateInstantAnswer(query));
if (instantCard) {
    resultsDiv.appendChild(instantCard);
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
            if (block.classList.contains("result--ad")) return;
            
            const linkEl = block.querySelector("a.result__a");
            const snipEl = block.querySelector(".result__snippet");
            
            if (!linkEl) return;
            
            const realUrl = unwrapUrl(
                linkEl.getAttribute("href") || ""
            );
            
            const title = linkEl.textContent.trim();
            const snippet = snipEl
            ? snipEl.textContent.trim().replace(/\[\d+\]|\[nb \d+\]/g, "")
            : "";
            
            if (!realUrl || !title) return;
            
            items.push({
                title,
                url: realUrl,
                snippet
            });
        });
        
        resultsDiv.replaceChildren();
        
        const topInstant = renderInstantCard(evaluateInstantAnswer(query));
        if (topInstant) {
            resultsDiv.appendChild(topInstant);
        }
        
        if (!items.length && !topInstant) {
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
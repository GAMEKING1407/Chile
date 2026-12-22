const historyList = document.getElementById("historyList");
const historyEmpty = document.getElementById("historyEmpty");

function renderHistory(entries) {
  historyList.replaceChildren();
  historyEmpty.hidden = entries.length !== 0;

  for (const entry of [...entries].reverse()) {
    const row = document.createElement("article");
    row.className = "internal-entry";

    const details = document.createElement("div");
    details.className = "internal-entry-details";

    const link = document.createElement("a");
    link.className = "internal-entry-title";
    link.href = entry.url;
    link.target = "_blank";
    link.rel = "noopener";
    link.textContent = entry.title || entry.url;

    const url = document.createElement("span");
    url.className = "internal-entry-url";
    url.textContent = entry.url;

    const visited = document.createElement("time");
    visited.className = "internal-entry-time";
    visited.textContent = entry.timestamp
      ? new Date(entry.timestamp).toLocaleString()
      : "";

    details.append(link, url, visited);
    row.append(details);
    historyList.append(row);
  }
}

window.setChileHistory = renderHistory;

document.getElementById("clearHistory").addEventListener("click", () => {
  window.location.href = "chile://history/clear";
});

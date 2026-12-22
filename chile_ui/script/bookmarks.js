const bookmarksList = document.getElementById("bookmarksList");
const bookmarksEmpty = document.getElementById("bookmarksEmpty");

function renderBookmarks(entries) {
  bookmarksList.replaceChildren();
  bookmarksEmpty.hidden = entries.length !== 0;

  for (const entry of entries) {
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

    const remove = document.createElement("button");
    remove.className = "internal-remove";
    remove.type = "button";
    remove.textContent = "Remove";
    remove.addEventListener("click", () => {
      window.location.href =
        `chile://bookmark/remove?url=${encodeURIComponent(entry.url)}`;
    });

    details.append(link, url);
    row.append(details, remove);
    bookmarksList.append(row);
  }
}

window.setChileBookmarks = renderBookmarks;

document.getElementById("bookmarkForm").addEventListener("submit", (event) => {
  event.preventDefault();
  const urlInput = document.getElementById("bookmarkUrl");
  const titleInput = document.getElementById("bookmarkTitle");
  const url = urlInput.value.trim();
  if (!url) return;

  window.location.href =
    `chile://bookmark/add?url=${encodeURIComponent(url)}` +
    `&title=${encodeURIComponent(titleInput.value.trim() || url)}`;
  titleInput.value = "";
});

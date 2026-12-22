window.CHILE_BANGS = {
  "!yt": "https://youtube.com" + "/results?search_query=",
  "!gh": "https://github.com" + "/search?q=",
  "!w": "https://wikipedia.org" + "/w/index.php?search=",
  "!r": "https://reddit.com" + "/search/?q=",
  "!g": "https://google.com" + "/search?q=",
  "!mdn": "https://mozilla.org" + "/en-US/search?q=",
};

window.CHILE_INTERNALS_READY = fetch("json/internals.json")
  .then((response) => {
    if (!response.ok) {
      throw new Error(`Failed to load json/internals.json (${response.status})`);
    }
    return response.json();
  })
  .then((pages) => {
    if (!Array.isArray(pages)) {
      throw new Error("json/internals.json must contain an array of pages");
    }
    return pages;
  })
  .catch((error) => {
    console.error("Could not load Chile internal pages:", error);
    return [];
  });

window.resolveChileQuery = async function (rawInput) {
  const raw = rawInput.trim();
  if (!raw) return null;

  const spaceIdx = raw.indexOf(" ");
  const token = (spaceIdx === -1 ? raw : raw.slice(0, spaceIdx)).toLowerCase();
  const rest = spaceIdx === -1 ? "" : raw.slice(spaceIdx + 1).trim();

  if (window.CHILE_BANGS[token]) {
    const target = window.CHILE_BANGS[token];
    if (target.startsWith("chile://")) return target;
    return rest ? target + encodeURIComponent(rest) : new URL(target).origin;
  }

  const internalPages = await window.CHILE_INTERNALS_READY;
  const internalPage = internalPages.find(
    (page) =>
      typeof page.name === "string" &&
      typeof page.path === "string" &&
      `!${page.name.toLowerCase().replace(/[^a-z0-9]/g, "")}` === token,
  );
  if (internalPage) return internalPage.path;

  if (/^(https?:\/\/|chile:\/\/|file:\/\/)/i.test(raw)) return raw;
  if (/^[\w-]+(\.[\w-]+)+/.test(raw) && !raw.includes(" ")) {
    return "https://" + raw;
  }

  return `results.html?q=${encodeURIComponent(raw)}`;
};

(function () {
  const root = document.documentElement;
  const settingsBtn = document.getElementById("settingsBtn");
  const settingsPopover = document.getElementById("settingsPopover");
  const settingsWrapper = document.getElementById("settingsWrapper");
  const presetGrid = document.getElementById("presetGrid");
  const layoutGrid = document.getElementById("layoutGrid");
  const activeThemeLabel = document.getElementById("activeThemeLabel");

  if (settingsBtn && settingsPopover && settingsWrapper) {
    settingsBtn.addEventListener("click", (e) => {
      e.stopPropagation();
      settingsPopover.classList.toggle("open");
    });

    document.addEventListener("click", (e) => {
      if (!settingsWrapper.contains(e.target)) {
        settingsPopover.classList.remove("open");
      }
    });
  }

  function applyPreset(preset) {
    if (!preset) return;

    Object.entries(preset.vars).forEach(([key, value]) => {
      root.style.setProperty(key, value);
    });

    localStorage.setItem("chile-preset-id", preset.id);

    if (activeThemeLabel) {
      activeThemeLabel.textContent = `Active: ${preset.name}`;
    }

    document.querySelectorAll(".theme-dot").forEach((dot) => {
      dot.classList.toggle("active", dot.dataset.id === preset.id);
    });

    root.dataset.theme = preset.id;
  }

  document.querySelectorAll(".shortcuts .chip").forEach((chip) => {
    if (chip.querySelector(".chip-icon-box")) return;
    try {
      const urlObj = new URL(chip.href);
      const domain = urlObj.hostname;
      const label = chip.textContent.trim();

      const box = document.createElement("span");
      box.className = "chip-icon-box";

      const img = document.createElement("img");
      img.className = "chip-favicon";
      img.alt = "";
      img.src = "https://githubusercontent.com" + domain;

      img.onerror = () => {
        if (!img.dataset.triedDdg) {
          img.dataset.triedDdg = "1";
          img.src = "https://duckduckgo.com" + domain + ".ico";
        } else {
          const badge = document.createElement("span");
          badge.className = "chip-monogram";
          badge.textContent = label.charAt(0).toUpperCase();
          img.replaceWith(badge);
        }
      };

      box.appendChild(img);
      chip.prepend(box);
    } catch (_) {}
  });

  async function initPresets() {
    try {
      const res = await fetch("json/color_presets.json");
      const presetsList = await res.json();

      if (presetGrid) {
        presetGrid.innerHTML = "";
        presetsList.forEach((preset) => {
          const btn = document.createElement("button");
          btn.type = "button";
          btn.className = "theme-dot";
          btn.dataset.id = preset.id;
          btn.title = preset.name;
          btn.style.background = preset.dot;
          btn.addEventListener("click", () => applyPreset(preset));
          presetGrid.appendChild(btn);
        });
      }

      const savedId =
        localStorage.getItem("chile-preset-id") || presetsList[0].id;
      const activePreset =
        presetsList.find((p) => p.id === savedId) || presetsList[0];
      applyPreset(activePreset);
    } catch (err) {
      console.error("Failed to load json/color_presets.json:", err);
    }
  }

  function applyLayout(layoutId) {
    if (!layoutId) layoutId = "classic";
    document.body.setAttribute("data-layout", layoutId);
    localStorage.setItem("chile-layout-id", layoutId);

    document.querySelectorAll(".layout-btn").forEach((btn) => {
      btn.classList.toggle("active", btn.dataset.id === layoutId);
    });
  }

  async function initLayouts() {
    if (!layoutGrid) {
      applyLayout(localStorage.getItem("chile-layout-id") || "classic");
      return;
    }

    try {
      const res = await fetch("json/layout_presets.json");
      const layoutsList = await res.json();

      layoutGrid.innerHTML = "";
      layoutsList.forEach((layout) => {
        const btn = document.createElement("button");
        btn.type = "button";
        btn.className = "layout-btn";
        btn.dataset.id = layout.id;
        btn.textContent = layout.name;
        btn.addEventListener("click", () => applyLayout(layout.id));
        layoutGrid.appendChild(btn);
      });

      const savedLayout =
        localStorage.getItem("chile-layout-id") || layoutsList[0].id;
      applyLayout(savedLayout);
    } catch (err) {
      console.error("Failed to load json/layout_presets.json:", err);
      applyLayout("classic");
    }
  }

  // Sync live if another tab/window changes color or layout
  window.addEventListener("storage", (e) => {
    if (e.key === "chile-preset-id") initPresets();
    if (e.key === "chile-layout-id") {
      applyLayout(e.newValue || "classic");
    }
  });

  initPresets();
  initLayouts();
})();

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
  const accentColorInput = document.getElementById("customAccentColor");
  const accentHoverColorInput = document.getElementById("customAccentHoverColor");
  const backgroundColorInput = document.getElementById("customBackgroundColor");
  const gradientColorInput = document.getElementById("customGradientColor");
  const textColorInput = document.getElementById("customTextColor");
  const mutedTextColorInput = document.getElementById("customMutedTextColor");
  const surfaceColorInput = document.getElementById("customSurfaceColor");
  const surfaceHoverColorInput = document.getElementById("customSurfaceHoverColor");
  const borderColorInput = document.getElementById("customBorderColor");
  const logoStartColorInput = document.getElementById("customLogoStartColor");
  const logoEndColorInput = document.getElementById("customLogoEndColor");
  const gradientEnabledInput = document.getElementById("customGradientEnabled");
  const applyCustomThemeButton = document.getElementById("applyCustomTheme");
  const discardCustomThemeButton = document.getElementById("discardCustomTheme");
  const customThemeStatus = document.getElementById("customThemeStatus");
  const CUSTOM_THEME_KEY = "chile-custom-theme";
  const customColorInputs = {
    "--accent": accentColorInput,
    "--accent-hover": accentHoverColorInput,
    "--bg-top": backgroundColorInput,
    "--bg-bottom": gradientColorInput,
    "--surface": surfaceColorInput,
    "--surface-hover": surfaceHoverColorInput,
    "--border": borderColorInput,
    "--text-main": textColorInput,
    "--text-muted": mutedTextColorInput,
    "--logo-start": logoStartColorInput,
    "--logo-end": logoEndColorInput,
  };
  let customThemeBaseVars = null;
  let savedCustomTheme = null;
  let presets = [];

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

  function syncThemeEditor(vars, backgroundMode) {
    if (!accentColorInput || !vars) return;
    Object.entries(customColorInputs).forEach(([key, input]) => {
      input.value = vars[key];
      input.disabled = false;
    });
    gradientEnabledInput.checked = backgroundMode !== "solid";
    gradientColorInput.disabled = !gradientEnabledInput.checked;
    gradientEnabledInput.disabled = false;
    applyCustomThemeButton.disabled = false;
    discardCustomThemeButton.disabled = false;
  }

  function buildCustomTheme() {
    const backgroundMode =
      !gradientEnabledInput || gradientEnabledInput.checked ? "gradient" : "solid";
    const vars = { ...customThemeBaseVars };
    Object.entries(customColorInputs).forEach(([key, input]) => {
      if (input) vars[key] = input.value;
    });

    return { name: "Custom theme", vars, backgroundMode };
  }

  function applyTheme(theme, id, persistSelection) {
    if (!theme) return;

    Object.entries(theme.vars).forEach(([key, value]) => {
      root.style.setProperty(key, value);
    });

    if (theme.backgroundMode === "solid") {
      root.style.setProperty("--page-background", theme.vars["--bg-top"]);
    } else if (id === "custom") {
      root.style.setProperty(
        "--page-background",
        `linear-gradient(135deg, ${theme.vars["--bg-top"]}, ${theme.vars["--bg-bottom"]})`,
      );
    } else {
      root.style.removeProperty("--page-background");
    }

    if (persistSelection) localStorage.setItem("chile-preset-id", id);

    if (activeThemeLabel) {
      activeThemeLabel.textContent = `Active: ${theme.name}`;
    }

    document.querySelectorAll(".theme-dot").forEach((dot) => {
      dot.classList.toggle("active", dot.dataset.id === id);
    });

    root.dataset.theme = id;
  }

  function applyPreset(preset) {
    if (!preset) return;
    applyTheme({ ...preset, backgroundMode: "gradient" }, preset.id, true);
    if (customThemeStatus) customThemeStatus.textContent = "";
  }

  function readCustomTheme() {
    const savedTheme = localStorage.getItem(CUSTOM_THEME_KEY);
    if (!savedTheme) return null;

    try {
      const theme = JSON.parse(savedTheme);
      const isValidColor = (value) => /^#[0-9a-f]{6}$/i.test(value);
      if (!customThemeBaseVars) return null;
      const vars = { ...customThemeBaseVars };
      if (
        !theme ||
        typeof theme.vars !== "object" ||
        !["gradient", "solid"].includes(theme.backgroundMode)
      ) {
        console.error("Saved custom theme has invalid color settings.");
        return null;
      }
      for (const key of Object.keys(customColorInputs)) {
        const value = theme.vars[key] || vars[key];
        if (!isValidColor(value)) {
          console.error("Saved custom theme has invalid color settings.");
          return null;
        }
        vars[key] = value;
      }
      return { name: "Custom theme", vars, backgroundMode: theme.backgroundMode };
    } catch (error) {
      console.error("Could not read the saved custom theme:", error);
      return null;
    }
  }

  function previewCustomTheme() {
    if (!customThemeBaseVars) return;
    const theme = buildCustomTheme();
    const mode = theme.backgroundMode;
    applyTheme(theme, "custom-preview", false);
    if (activeThemeLabel) activeThemeLabel.textContent = "Preview: Custom theme";
    if (mode === "solid") {
      root.style.setProperty("--page-background", theme.vars["--bg-top"]);
    } else {
      root.style.setProperty(
        "--page-background",
        `linear-gradient(135deg, ${theme.vars["--bg-top"]}, ${theme.vars["--bg-bottom"]})`,
      );
    }
    if (customThemeStatus) {
      customThemeStatus.textContent = "Preview only — apply to save this theme.";
    }
  }

  function saveCustomTheme() {
    const theme = buildCustomTheme();
    localStorage.setItem(CUSTOM_THEME_KEY, JSON.stringify(theme));
    savedCustomTheme = theme;
    const customButton = document.querySelector('.theme-dot[data-id="custom"]');
    if (customButton) {
      customButton.style.background =
        theme.backgroundMode === "solid"
          ? theme.vars["--bg-top"]
          : `linear-gradient(135deg, ${theme.vars["--bg-top"]}, ${theme.vars["--bg-bottom"]})`;
    }
    applyTheme(theme, "custom", true);
    if (customThemeStatus) customThemeStatus.textContent = "Custom theme applied and saved.";
  }

  function discardCustomTheme() {
    const selectedId = localStorage.getItem("chile-preset-id") || "light-red";
    if (selectedId === "custom") {
      if (savedCustomTheme) applyTheme(savedCustomTheme, "custom", false);
      else applyPreset(presets[0]);
    } else {
      const selectedPreset =
        presets.find((preset) => preset.id === selectedId) || presets[0];
      applyTheme({ ...selectedPreset, backgroundMode: "gradient" }, selectedPreset.id, false);
    }
    syncThemeEditor(
      savedCustomTheme ? savedCustomTheme.vars : customThemeBaseVars,
      savedCustomTheme ? savedCustomTheme.backgroundMode : "gradient",
    );
    if (customThemeStatus) customThemeStatus.textContent = "Unsaved changes discarded.";
  }

  function activateCustomTheme() {
    if (savedCustomTheme) {
      applyTheme(savedCustomTheme, "custom", true);
      syncThemeEditor(savedCustomTheme.vars, savedCustomTheme.backgroundMode);
    } else {
      saveCustomTheme();
    }
    if (customThemeStatus) customThemeStatus.textContent = "";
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
      presets = presetsList;
      const defaultPreset =
        presetsList.find((preset) => preset.id === "light-red") || presetsList[0];
      customThemeBaseVars = { ...defaultPreset.vars };
      savedCustomTheme = readCustomTheme();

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

        const customButton = document.createElement("button");
        customButton.type = "button";
        customButton.className = "theme-dot theme-dot-custom";
        customButton.dataset.id = "custom";
        customButton.title = "Custom theme";
        customButton.setAttribute("aria-label", "Custom theme");
        customButton.textContent = "C";
        const customSwatch = savedCustomTheme || {
          vars: customThemeBaseVars,
          backgroundMode: "gradient",
        };
        customButton.style.background =
          customSwatch.backgroundMode === "solid"
            ? customSwatch.vars["--bg-top"]
            : `linear-gradient(135deg, ${customSwatch.vars["--bg-top"]}, ${customSwatch.vars["--bg-bottom"]})`;
        customButton.addEventListener("click", activateCustomTheme);
        presetGrid.appendChild(customButton);
      }

      const editorTheme = savedCustomTheme || {
        vars: customThemeBaseVars,
        backgroundMode: "gradient",
      };
      syncThemeEditor(editorTheme.vars, editorTheme.backgroundMode);

      const savedId = localStorage.getItem("chile-preset-id") || presetsList[0].id;
      if (savedId === "custom") {
        if (savedCustomTheme) applyTheme(savedCustomTheme, "custom", false);
        else applyPreset(presetsList[0]);
      } else {
        const activePreset =
          presetsList.find((preset) => preset.id === savedId) || presetsList[0];
        applyPreset(activePreset);
      }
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
    if (e.key === "chile-preset-id" || e.key === CUSTOM_THEME_KEY) initPresets();
    if (e.key === "chile-layout-id") {
      applyLayout(e.newValue || "classic");
    }
  });

  [
    ...Object.values(customColorInputs),
  ].forEach((input) => {
    if (input) input.addEventListener("input", previewCustomTheme);
  });
  if (gradientEnabledInput) {
    gradientEnabledInput.addEventListener("change", () => {
      gradientColorInput.disabled = !gradientEnabledInput.checked;
      previewCustomTheme();
    });
  }
  if (applyCustomThemeButton) {
    applyCustomThemeButton.addEventListener("click", saveCustomTheme);
  }
  if (discardCustomThemeButton) {
    discardCustomThemeButton.addEventListener("click", discardCustomTheme);
  }

  initPresets();
  initLayouts();
})();

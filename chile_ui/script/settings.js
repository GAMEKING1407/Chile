const angleModeSelect = document.getElementById("calculatorAngleMode");
const openResultsCheckbox = document.getElementById("openResultsInNewTab");
const saveStatus = document.getElementById("settingsSaveStatus");

function loadSettings() {
  angleModeSelect.value =
    localStorage.getItem("chile-calculator-angle-mode") === "degrees"
      ? "degrees"
      : "radians";
  openResultsCheckbox.checked =
    localStorage.getItem("chile-open-results-new-tab") === "true";
}

function showSavedStatus() {
  saveStatus.textContent = "Settings saved.";
}

angleModeSelect.addEventListener("change", () => {
  localStorage.setItem("chile-calculator-angle-mode", angleModeSelect.value);
  showSavedStatus();
});

openResultsCheckbox.addEventListener("change", () => {
  localStorage.setItem(
    "chile-open-results-new-tab",
    String(openResultsCheckbox.checked)
  );
  showSavedStatus();
});

window.addEventListener("storage", (event) => {
  if (
    event.key === "chile-calculator-angle-mode" ||
    event.key === "chile-open-results-new-tab"
  ) {
    loadSettings();
  }
});

loadSettings();

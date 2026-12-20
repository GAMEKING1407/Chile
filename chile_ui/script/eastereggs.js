import { query } from "./results.js";

const search_query = query.trim().toLowerCase();
const search_widget = document.getElementById("search-widget");

if (["flip a coin", "flip coin", "toss a coin", "toss coin"].includes(search_query)) {
  search_widget.innerHTML = `
    <div class="coin-widget">
      <div id="coin-result" class="coin-result" role="status" aria-live="polite">?</div>
      <button id="flip-coin" class="roll-btn" type="button">Flip a coin</button>
    </div>
  `;

  const flipButton = document.getElementById("flip-coin");
  const result = document.getElementById("coin-result");

  flipButton.addEventListener("click", () => {
    flipButton.disabled = true;
    result.classList.add("flipping");

    setTimeout(() => {
      result.classList.remove("flipping");
      result.textContent = Math.random() < 0.5 ? "Heads" : "Tails";
      flipButton.disabled = false;
    }, 600);
  });
}

if (["knock knock"].includes(search_query)) {
  search_widget.innerHTML = `
    <p style="text-align: center; font-size: 36px;">Who's there?</p>
  `;
}


if (search_query === "roll a die" || search_query === "roll a dice" || search_query === "roll dice" || search_query === "roll die") {
  search_widget.innerHTML = `
    <div class="dice-widget">
      <div class="die-stage">
        <div id="die-result" class="die-cube" role="img" aria-live="polite" aria-label="A six-sided die, not rolled yet">
          <div class="die-face die-front" aria-hidden="true"><span class="pip pip-5"></span></div>
          <div class="die-face die-back" aria-hidden="true"><span class="pip pip-1"></span><span class="pip pip-3"></span><span class="pip pip-4"></span><span class="pip pip-6"></span><span class="pip pip-7"></span><span class="pip pip-9"></span></div>
          <div class="die-face die-right" aria-hidden="true"><span class="pip pip-1"></span><span class="pip pip-5"></span><span class="pip pip-9"></span></div>
          <div class="die-face die-left" aria-hidden="true"><span class="pip pip-1"></span><span class="pip pip-3"></span><span class="pip pip-7"></span><span class="pip pip-9"></span></div>
          <div class="die-face die-top" aria-hidden="true"><span class="pip pip-1"></span><span class="pip pip-9"></span></div>
          <div class="die-face die-bottom" aria-hidden="true"><span class="pip pip-1"></span><span class="pip pip-3"></span><span class="pip pip-5"></span><span class="pip pip-7"></span><span class="pip pip-9"></span></div>
        </div>
      </div>
      <button id="roll-die" class="roll-btn" type="button">Roll a die</button>
    </div>
  `;

  const rollButton = document.getElementById("roll-die");
  const resultBox = document.getElementById("die-result");
  const orientations = {
    1: ["0deg", "0deg"],
    2: ["-90deg", "0deg"],
    3: ["0deg", "-90deg"],
    4: ["0deg", "90deg"],
    5: ["90deg", "0deg"],
    6: ["0deg", "180deg"]
  };
  let currentOrientation = orientations[1];

  rollButton.addEventListener("click", () => {
    rollButton.disabled = true;
    const result = Math.floor(Math.random() * 6) + 1;
    const nextOrientation = orientations[result];
    const reducedMotion = window.matchMedia("(prefers-reduced-motion: reduce)").matches;
    const rollDuration = reducedMotion ? 0 : 800;

    if (rollDuration > 0) {
      resultBox.style.setProperty("--start-x", currentOrientation[0]);
      resultBox.style.setProperty("--start-y", currentOrientation[1]);
      resultBox.style.setProperty("--die-x", nextOrientation[0]);
      resultBox.style.setProperty("--die-y", nextOrientation[1]);
      resultBox.classList.add("rolling");
    } else {
      resultBox.classList.remove("rolling");
      resultBox.style.setProperty("--die-x", nextOrientation[0]);
      resultBox.style.setProperty("--die-y", nextOrientation[1]);
    }

    setTimeout(() => {
      resultBox.classList.remove("rolling");
      resultBox.setAttribute("aria-label", `Die shows ${result}`);
      currentOrientation = nextOrientation;
      rollButton.disabled = false;
    }, rollDuration);
  });
}

if (search_query === "google" || search_query === "bing" || search_query === "duckduckgo" || search_query === "yahoo" || search_query === "baidu" || search_query === "yandex") {
  search_widget.innerHTML = `
    <p style="text-align: center; font-size: 36px;">WE DON'T DO THAT HERE</p>
  `;
}

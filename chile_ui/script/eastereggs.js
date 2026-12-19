import { query } from "./results.js";

const search_query = query.trim().toLowerCase();
const search_widget = document.getElementById("search-widget");

if (search_query === "roll a die" || search_query === "roll a dice") {
    search_widget.innerHTML = `
    <div class="dice-widget">
      <div id="die-result" class="die-box">?</div>
      <button id="roll-die" class="roll-btn">Roll a die</button>
    </div>
  `;

    const rollButton = document.getElementById("roll-die");
    const resultBox = document.getElementById("die-result");

    rollButton.addEventListener("click", () => {
        rollButton.disabled = true;
        resultBox.classList.add("rolling");

        const shuffle = setInterval(() => {
            resultBox.textContent = Math.floor(Math.random() * 6) + 1;
        }, 60);

        setTimeout(() => {
            clearInterval(shuffle);
            resultBox.classList.remove("rolling");
            resultBox.textContent = Math.floor(Math.random() * 6) + 1;
            rollButton.disabled = false;
        }, 400);
    });
}

if (search_query === "google" || search_query === "bing" || search_query === "duckduckgo" || search_query === "yahoo" || search_query === "baidu" || search_query === "yandex") {
    search_widget.innerHTML = `
    <p style="text-align: center; font-size: 36px;">WE DON'T DO THAT HERE</p>
  `;
}

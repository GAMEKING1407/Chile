import { query } from "./results.js";

const search_query = query.trim().toLowerCase();
const search_widget = document.getElementById("search-widget");

const definition_match = query.match(/^define(?:\s+(.+))?$/i);
if (definition_match) {
  const word = (definition_match[1] || "").trim();
  const card = document.createElement("section");
  card.className = "card definition-card";
  card.setAttribute("aria-live", "polite");

  const heading = document.createElement("h2");
  heading.className = "definition-word";
  heading.textContent = word ? `Definition: ${word}` : "Define a word";

  const status = document.createElement("p");
  status.className = "definition-status";
  status.textContent = word
    ? `Looking up “${word}”…`
    : "Enter a word after “define” to look it up.";

  card.append(heading, status);
  search_widget.replaceChildren(card);

  function addAttribution(entry) {
    const attribution = document.createElement("p");
    attribution.className = "definition-attribution";
    attribution.append("Source: ");

    const sourceUrl = Array.isArray(entry.sourceUrls)
      ? entry.sourceUrls.find((url) => typeof url === "string")
      : null;
    const license = entry.license;

    function addLink(label, rawUrl) {
      try {
        const url = new URL(rawUrl);
        if (url.protocol !== "https:" && url.protocol !== "http:") return false;
        const link = document.createElement("a");
        link.href = url.href;
        link.target = "_blank";
        link.rel = "noopener noreferrer";
        link.textContent = label;
        attribution.append(link);
        return true;
      } catch {
        return false;
      }
    }

    if (!sourceUrl || !addLink("dictionary source", sourceUrl)) {
      attribution.append("Dictionary API");
    }
    if (license && typeof license.url === "string") {
      attribution.append(" · ");
      addLink(
        typeof license.name === "string" ? license.name : "License",
        license.url,
      );
    }
    card.append(attribution);
  }

  async function showDefinition() {
    if (!word) return;

    try {
      const response = await fetch(
        `https://api.dictionaryapi.dev/api/v2/entries/en/${encodeURIComponent(word)}`,
      );
      if (response.status === 404) {
        status.textContent = `No definition found for “${word}”.`;
        return;
      }
      if (!response.ok) {
        throw new Error(`Dictionary API returned ${response.status}.`);
      }

      const entries = await response.json();
      const entry = Array.isArray(entries) ? entries[0] : null;
      if (!entry || !Array.isArray(entry.meanings)) {
        status.textContent = `No definition found for “${word}”.`;
        return;
      }

      if (typeof entry.phonetic === "string" && entry.phonetic) {
        const phonetic = document.createElement("p");
        phonetic.className = "definition-phonetic";
        phonetic.textContent = entry.phonetic;
        card.insertBefore(phonetic, status);
      }

      const meanings = document.createElement("div");
      meanings.className = "definition-meanings";
      let definitionCount = 0;
      for (const meaning of entry.meanings) {
        if (!Array.isArray(meaning.definitions) || !meaning.definitions.length) {
          continue;
        }

        const section = document.createElement("section");
        section.className = "definition-meaning";
        if (typeof meaning.partOfSpeech === "string") {
          const partOfSpeech = document.createElement("h3");
          partOfSpeech.className = "definition-part-of-speech";
          partOfSpeech.textContent = meaning.partOfSpeech;
          section.append(partOfSpeech);
        }

        const list = document.createElement("ol");
        list.className = "definition-list";
        for (const item of meaning.definitions) {
          if (definitionCount >= 6) break;
          if (!item || typeof item.definition !== "string") continue;

          const definition = document.createElement("li");
          definition.textContent = item.definition;
          if (typeof item.example === "string" && item.example) {
            const example = document.createElement("p");
            example.className = "definition-example";
            example.textContent = `Example: ${item.example}`;
            definition.append(example);
          }
          list.append(definition);
          definitionCount += 1;
        }

        if (list.childElementCount) {
          section.append(list);
          meanings.append(section);
        }
        if (definitionCount >= 6) break;
      }

      if (!definitionCount) {
        status.textContent = `No definition found for “${word}”.`;
        return;
      }

      status.remove();
      card.append(meanings);
      addAttribution(entry);
    } catch (error) {
      console.error("Dictionary lookup failed:", error);
      status.textContent = `Could not look up “${word}”. Check your connection and try again.`;
    }
  }

  showDefinition();
}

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

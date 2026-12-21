(() => {
  const RELEASE_API_URL =
    "https://api.github.com/repos/GAMEKING1407/Chile/releases/latest";
  const DISMISSED_RELEASE_KEY = "chile-dismissed-update";
  const backdrop = document.getElementById("updateModalBackdrop");
  const versionLabel = document.getElementById("updateModalVersion");
  const downloadLink = document.getElementById("updateDownloadLink");
  const dismissButton = document.getElementById("dismissUpdateBtn");

  let releaseTag = "";

  function dismissUpdate() {
    backdrop.classList.remove("open");
    backdrop.setAttribute("aria-hidden", "true");

    try {
      localStorage.setItem(DISMISSED_RELEASE_KEY, releaseTag);
    } catch (error) {
      console.error("Could not remember dismissed Chile update:", error);
    }
  }

  dismissButton.addEventListener("click", dismissUpdate);

  async function checkForUpdate() {
    try {
      const response = await fetch(RELEASE_API_URL, {
        headers: { Accept: "application/vnd.github+json" },
        cache: "no-store",
      });

      if (!response.ok) {
        throw new Error(`GitHub release check failed (${response.status})`);
      }

      const release = await response.json();
      if (
        !release ||
        typeof release.tag_name !== "string" ||
        !Array.isArray(release.assets)
      ) {
        throw new Error("GitHub returned an invalid latest release.");
      }

      releaseTag = release.tag_name;
      if (localStorage.getItem(DISMISSED_RELEASE_KEY) === releaseTag) {
        return;
      }

      const installer = release.assets.find(
        (asset) =>
          asset.name === "ChileSetup.zip" &&
          asset.state === "uploaded" &&
          typeof asset.browser_download_url === "string",
      );
      const releaseUrl =
        typeof release.html_url === "string" ? release.html_url : "";
      const downloadUrl = installer
        ? installer.browser_download_url
        : releaseUrl;

      if (!downloadUrl) {
        throw new Error("The latest release has no installer or release page.");
      }

      versionLabel.textContent = release.name || release.tag_name;
      downloadLink.href = downloadUrl;
      if (!installer) {
        downloadLink.textContent = "View latest release";
        document.getElementById("updateModalDescription").textContent =
          "The installer is not attached to this release. View the release page for download options.";
      }

      downloadLink.addEventListener("click", dismissUpdate, { once: true });
      backdrop.classList.add("open");
      backdrop.setAttribute("aria-hidden", "false");
    } catch (error) {
      console.error("Could not check for Chile updates:", error);
    }
  }

  checkForUpdate();
})();

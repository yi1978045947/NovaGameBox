(function () {
  var launcher = document.querySelector(".launcher");
  var updateText = document.querySelector("[data-role='update-text']");
  var updateProgress = document.querySelector("[data-role='update-progress']");
  var updateSummary = document.querySelector("[data-role='update-summary']");
  var particleCanvas = document.querySelector("[data-role='login-particles']");
  var particleContext = particleCanvas ? particleCanvas.getContext("2d") : null;
  var recentGamesRoot = document.querySelector("[data-role='recent-games']");
  var recentEmpty = document.querySelector("[data-role='recent-empty']");
  var libraryGrid = document.querySelector("[data-role='library-grid']");
  var libraryEmpty = document.querySelector("[data-role='library-empty']");
  var libraryCount = document.querySelector("[data-role='library-count']");
  var searchForm = document.querySelector("[data-role='search-form']");
  var searchInput = document.querySelector("[data-role='search-input']");
  var contentFrame = document.querySelector("[data-role='content-frame']");
  var referenceBrowser = document.querySelector("[data-role='reference-browser']");
  var referenceFrame = document.querySelector("[data-role='reference-frame']");
  var referenceTitle = document.querySelector("[data-role='reference-title']");
  var downloadState = document.querySelector("[data-role='download-state']");
  var downloadList = document.querySelector("[data-role='download-list']");
  var addGameModal = document.querySelector("[data-role='add-game-modal']");
  var addGameStatus = document.querySelector("[data-role='add-game-status']");
  var addGameSummary = document.querySelector("[data-role='add-game-summary']");
  var addGameGrid = document.querySelector("[data-role='add-game-grid']");
  var gameDetailShell = document.querySelector("[data-role='game-detail-shell']");
  var gameDetailFrame = document.querySelector("[data-role='game-detail-frame']");
  var gameDetailTitle = document.querySelector("[data-role='game-detail-title']");
  var gameDetailStatus = document.querySelector("[data-role='game-detail-status']");
  var gameDetailIcon = document.querySelector("[data-role='game-detail-icon']");
  var gameDetailLaunch = document.querySelector("[data-role='game-detail-launch']");
  var gameContextMenu = document.querySelector("[data-role='game-context-menu']");
  var panels = {
    library: document.querySelector("[data-role='library-panel']"),
    downloads: document.querySelector("[data-role='download-center']"),
    settings: document.querySelector("[data-role='settings-panel']"),
    community: document.querySelector("[data-role='community-panel']"),
    friends: document.querySelector("[data-role='friends-panel']"),
    assistant: document.querySelector("[data-role='assistant-panel']"),
    developer: document.querySelector("[data-role='developer-panel']")
  };
  var particles = [];
  var updateTimer = 0;
  var animationStarted = false;
  var downloadTasks = [];
  var currentReferenceUrl = "";
  var pendingAddGames = [];
  var currentGameId = "";
  var contextGameId = "";
  var searchSuggestions = [
    "搜索游戏、资讯、攻略",
    "冒险岛 活动 公告",
    "输入网址或关键词",
    "版本下载与启动器帮助"
  ];
  var searchSuggestionIndex = 0;
  var searchPlaceholderTimer = 0;

  function escapeHtml(value) {
    return String(value || "")
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;");
  }

  function hasBrokenText(value) {
    return /�/.test(String(value || ""));
  }

  function getGameAsset(game) {
    var catalog = window.NovaGameCatalog || {};
    var assets = catalog.gameAssets || {};
    return game && game.id ? (assets[game.id] || {}) : {};
  }

  function getDisplayStatus(game) {
    var asset = getGameAsset(game);

    if (game && game.installed) {
      return "已安装 · 可启动";
    }

    if ((game && game.sizeText) || asset.sizeText) {
      return "可下载 · " + ((game && game.sizeText) || asset.sizeText);
    }

    if (game && game.status && !hasBrokenText(game.status)) {
      return game.status;
    }

    return "未安装";
  }

  function renderGameIcon(game, className) {
    var asset = getGameAsset(game);
    var label = (game && game.icon) || (game && game.name ? game.name.slice(0, 1) : "N");
    var iconUrl = (game && (game.iconUrl || game.iconPath)) || asset.iconUrl;
    var classValue = className || "game-icon";

    if (iconUrl) {
      return '<span class="' + classValue + ' has-image"><img src="' + escapeHtml(iconUrl) + '" alt="" loading="lazy"></span>';
    }

    return '<span class="' + classValue + '">' + escapeHtml(label) + '</span>';
  }

  function findGameById(gameId) {
    var games = getRecentGames().concat(getLibraryGames());
    for (var index = 0; index < games.length; index += 1) {
      if (games[index].id === gameId) {
        return games[index];
      }
    }

    var asset = getGameAsset({ id: gameId });
    return asset.name ? {
      id: gameId,
      name: asset.name,
      iconUrl: asset.iconUrl,
      storePage: asset.storePage,
      installed: false
    } : null;
  }

  function getGameHomeUrl(game) {
    var asset = getGameAsset(game);
    return (game && game.storePage) || asset.storePage || "./pages/store.html";
  }

  function closeGameDetail() {
    currentGameId = "";
    if (!gameDetailShell) {
      return;
    }

    gameDetailShell.removeAttribute("data-game-entry");
    gameDetailShell.removeAttribute("data-game-id");
    gameDetailShell.classList.remove("is-open");
    gameDetailShell.setAttribute("aria-hidden", "true");
    if (gameDetailFrame) {
      gameDetailFrame.setAttribute("src", "about:blank");
    }
  }

  function openGameDetail(gameId) {
    var game = findGameById(gameId);
    if (!game || !gameDetailShell) {
      return;
    }

    currentGameId = game.id;
    gameDetailShell.setAttribute("data-game-entry", "detail");
    gameDetailShell.setAttribute("data-game-id", game.id);
    setActiveSection("store");
    setTopSection("library");
    closeGameContextMenu();

    if (gameDetailTitle) {
      gameDetailTitle.textContent = game.name || game.id;
    }
    if (gameDetailStatus) {
      gameDetailStatus.textContent = getDisplayStatus(game);
    }
    if (gameDetailIcon) {
      gameDetailIcon.outerHTML = renderGameIcon(game, "game-detail-icon");
      gameDetailIcon = document.querySelector("[data-role='game-detail-icon']") || document.querySelector(".game-detail-icon");
    }
    if (gameDetailLaunch) {
      gameDetailLaunch.setAttribute("data-game-id", game.id);
      gameDetailLaunch.setAttribute("data-game-action", game.installed ? "launch" : "download");
      gameDetailLaunch.textContent = game.installed ? "启动" : "下载" + (game.sizeText ? " " + game.sizeText : "");
    }
    if (gameDetailFrame) {
      gameDetailFrame.setAttribute("src", getGameHomeUrl(game));
    }

    gameDetailShell.classList.add("is-open");
    gameDetailShell.setAttribute("aria-hidden", "false");
  }

  function closeGameContextMenu() {
    contextGameId = "";
    if (!gameContextMenu) {
      return;
    }

    gameContextMenu.classList.remove("is-open");
    gameContextMenu.setAttribute("aria-hidden", "true");
  }

  function openGameContextMenu(event, gameId) {
    if (!gameContextMenu || !gameId) {
      return;
    }

    event.preventDefault();
    event.stopPropagation();
    contextGameId = gameId;
    var menuWidth = 260;
    var menuHeight = 272;
    var left = Math.min(event.clientX, Math.max(0, window.innerWidth - menuWidth - 8));
    var top = Math.min(event.clientY, Math.max(0, window.innerHeight - menuHeight - 8));
    gameContextMenu.style.left = left + "px";
    gameContextMenu.style.top = top + "px";
    gameContextMenu.classList.add("is-open");
    gameContextMenu.setAttribute("aria-hidden", "false");
  }

  function showScreen(name) {
    launcher.setAttribute("data-screen", name);
    document.querySelectorAll("[data-view]").forEach(function (screen) {
      screen.classList.toggle("is-active", screen.getAttribute("data-view") === name);
    });
  }

  function setTopSection(section) {
    document.querySelectorAll("[data-top-section]").forEach(function (button) {
      button.classList.toggle("active", button.getAttribute("data-top-section") === section);
    });
  }

  function cycleSearchPlaceholder() {
    if (!searchInput || !searchSuggestions.length) {
      return;
    }

    clearInterval(searchPlaceholderTimer);
    searchInput.setAttribute("placeholder", searchSuggestions[searchSuggestionIndex]);
    searchPlaceholderTimer = setInterval(function () {
      if (document.activeElement === searchInput || searchInput.value) {
        return;
      }

      searchSuggestionIndex = (searchSuggestionIndex + 1) % searchSuggestions.length;
      searchInput.setAttribute("placeholder", searchSuggestions[searchSuggestionIndex]);
    }, 4200);
  }

  function setProgress(value, text) {
    updateProgress.style.width = Math.max(0, Math.min(100, value)) + "%";
    updateText.textContent = text;
  }

  function setActiveSection(section) {
    setTopSection(section);
    document.querySelectorAll("[data-section]").forEach(function (button) {
      button.classList.toggle("active", button.getAttribute("data-section") === section);
    });

    Object.keys(panels).forEach(function (name) {
      var panel = panels[name];
      if (!panel) {
        return;
      }

      var isOpen = name === section;
      panel.classList.toggle("is-open", isOpen);
      panel.setAttribute("aria-hidden", isOpen ? "false" : "true");
    });

    if (section === "store") {
      Object.keys(panels).forEach(function (name) {
        var panel = panels[name];
        if (!panel) {
          return;
        }
        panel.classList.remove("is-open");
        panel.setAttribute("aria-hidden", "true");
      });
    } else if (section === "library") {
      scanLocalGames();
    } else if (section === "downloads") {
      refreshDownloadTasks();
    }
  }

  function runUpdateCheck() {
    showScreen("update");
    clearInterval(updateTimer);
    var progress = 6;
    setProgress(progress, "正在检查启动器更新");

    updateTimer = setInterval(function () {
      progress += progress < 72 ? 9 : 4;
      if (progress >= 88) {
        clearInterval(updateTimer);
      }
      setProgress(progress, progress < 48 ? "正在校验本地资源" : "正在同步版本信息");
    }, 180);

    window.novaNative.call("app.checkUpdate", { channel: "dev" })
      .then(function (result) {
        setTimeout(function () {
          clearInterval(updateTimer);
          setProgress(100, result.hasUpdate ? "发现新版本，准备更新" : "更新检查完成，当前已是最新版本");
          if (updateSummary) {
            updateSummary.textContent = result.version ? "dev 通道 · " + result.version : "dev 通道 · 本地资源可用";
          }
          setTimeout(function () {
            showScreen("login");
          }, 520);
        }, 650);
      })
      .catch(function () {
        clearInterval(updateTimer);
        setProgress(100, "更新服务暂不可用，进入离线登录");
        if (updateSummary) {
          updateSummary.textContent = "NativeBridge 未连接 · 使用浏览器预览数据";
        }
        setTimeout(function () {
          showScreen("login");
        }, 800);
      });
  }

  function createParticles(width, height) {
    particles = [];
    for (var index = 0; index < 90; index += 1) {
      particles.push({
        x: Math.random() * width,
        y: Math.random() * height,
        radius: 0.8 + Math.random() * 2.2,
        speedX: 0.08 + Math.random() * 0.32,
        speedY: -0.04 + Math.random() * 0.12,
        alpha: 0.18 + Math.random() * 0.58,
        warm: Math.random() > 0.72
      });
    }
  }

  function resizeParticleCanvas() {
    if (!particleCanvas) {
      return;
    }

    var width = particleCanvas.clientWidth || window.innerWidth;
    var height = particleCanvas.clientHeight || window.innerHeight;
    if (particleCanvas.width !== width || particleCanvas.height !== height) {
      particleCanvas.width = width;
      particleCanvas.height = height;
      createParticles(width, height);
    }
  }

  function drawLoginParticles() {
    if (!particleContext || !particleCanvas) {
      return;
    }

    resizeParticleCanvas();
    var width = particleCanvas.width;
    var height = particleCanvas.height;
    var gradient = particleContext.createRadialGradient(width * 0.05, height * 0.05, 0, width * 0.05, height * 0.05, width * 0.36);
    gradient.addColorStop(0, "rgba(255, 174, 66, 0.26)");
    gradient.addColorStop(0.42, "rgba(50, 158, 130, 0.13)");
    gradient.addColorStop(1, "rgba(0, 0, 0, 0)");

    particleContext.clearRect(0, 0, width, height);
    particleContext.fillStyle = gradient;
    particleContext.fillRect(0, 0, width, height);

    particles.forEach(function (particle) {
      particle.x += particle.speedX;
      particle.y += particle.speedY;
      if (particle.x > width + 8) {
        particle.x = -8;
      }
      if (particle.y < -8) {
        particle.y = height + 8;
      }

      particleContext.beginPath();
      particleContext.fillStyle = particle.warm
        ? "rgba(255, 139, 37, " + particle.alpha + ")"
        : "rgba(178, 231, 255, " + particle.alpha + ")";
      particleContext.arc(particle.x, particle.y, particle.radius, 0, Math.PI * 2);
      particleContext.fill();
    });

    requestAnimationFrame(drawLoginParticles);
  }

  function startAnimations() {
    if (animationStarted) {
      return;
    }

    animationStarted = true;
    resizeParticleCanvas();
    drawLoginParticles();
  }

  function getRecentGames() {
    var catalog = window.NovaGameCatalog || {};
    return catalog.recentGames || [];
  }

  function getLibraryGames() {
    var catalog = window.NovaGameCatalog || {};
    return Array.isArray(catalog.recentGames) ? catalog.recentGames : [];
  }

  function renderGameCatalog() {
    var recentGames = getRecentGames();
    var libraryGames = getLibraryGames();

    if (recentGamesRoot) {
      recentGamesRoot.innerHTML = recentGames.slice(0, 5).map(function (game) {
        return '<button class="recent-game" data-game-entry="recent" data-game-id="' + escapeHtml(game.id) + '">'
          + renderGameIcon(game, "recent-game-icon")
          + '<strong>' + escapeHtml(game.name) + '</strong></button>';
      }).join("");
    }

    if (libraryGrid) {
      libraryGrid.innerHTML = libraryGames.map(function (game) {
        var action = game.installed ? "启动" : "下载";
        return '<article class="library-card" data-game-entry="library" data-game-id="' + escapeHtml(game.id) + '">'
          + renderGameIcon(game, "game-icon")
          + '<strong>' + escapeHtml(game.name) + '</strong>'
          + '<small>' + escapeHtml(getDisplayStatus(game)) + '</small>'
          + '<button data-game-action="' + (game.installed ? "launch" : "download") + '" data-game-id="' + escapeHtml(game.id) + '">' + action + '</button>'
          + '</article>';
      }).join("");
    }

    if (libraryEmpty) {
      libraryEmpty.style.display = libraryGames.length ? "none" : "grid";
    }

    if (libraryCount) {
      libraryCount.textContent = libraryGames.length + " 款";
    }

    if (recentEmpty) {
      recentEmpty.style.display = recentGames.length ? "none" : "block";
    }
  }

  function applyScannedGames(response) {
    var catalog = window.NovaGameCatalog || {};
    var scanned = (response && response.games) || [];
    catalog.recentGames = scanned;
    window.NovaGameCatalog = catalog;
    renderGameCatalog();
  }

  function scanLocalGames() {
    return window.novaNative.call("game.scan", { mode: "local" })
      .then(applyScannedGames)
      .catch(function () {
        var emptyResponse = { games: [] };
        applyScannedGames(emptyResponse);
        return emptyResponse;
      });
  }

  function minimumScanDuration(duration) {
    return new Promise(function (resolve) {
      setTimeout(resolve, duration);
    });
  }

  function setAddGameScanning(isScanning) {
    if (!addGameModal) {
      return;
    }

    if (isScanning) {
      addGameModal.classList.add("is-scanning");
    } else {
      addGameModal.classList.remove("is-scanning");
    }
  }

  function renderAddGameResults(games) {
    pendingAddGames = Array.isArray(games) ? games : [];

    if (addGameStatus) {
      addGameStatus.textContent = pendingAddGames.length ? "扫描完成" : "未扫描到可添加游戏";
    }

    if (addGameSummary) {
      addGameSummary.textContent = "已经扫描到" + pendingAddGames.length + "款游戏：";
    }

    if (!addGameGrid) {
      return;
    }

    if (!pendingAddGames.length) {
      addGameGrid.innerHTML = '<div class="add-game-empty">可以点击“手动继续添加”选择游戏安装目录。</div>';
      return;
    }

    addGameGrid.innerHTML = pendingAddGames.map(function (game) {
      return '<article class="add-game-card">'
        + renderGameIcon(game, "add-game-icon")
        + '<strong>' + escapeHtml(game.name || "本地游戏") + '</strong>'
        + '</article>';
    }).join("");
  }

  function openAddGameModal() {
    if (!addGameModal) {
      scanLocalGames();
      return;
    }

    addGameModal.classList.add("is-open");
    addGameModal.setAttribute("aria-hidden", "false");
    addGameModal.classList.add("is-scanning");
    if (addGameStatus) {
      addGameStatus.textContent = "正在自动扫描本地游戏...";
    }
    if (addGameSummary) {
      addGameSummary.textContent = "正在检查快捷方式、注册表与常见安装目录：";
    }
    if (addGameGrid) {
      addGameGrid.innerHTML = "";
    }

    Promise.all([
      window.novaNative.call("game.scan", { mode: "local", surface: "add-game-modal" })
        .catch(function () {
          return { games: [] };
        }),
      minimumScanDuration(900)
    ]).then(function (results) {
        var response = results[0];
        addGameModal.classList.remove("is-scanning");
        applyScannedGames(response);
        renderAddGameResults((response && response.games) || []);
      })
      .catch(function () {
        setAddGameScanning(false);
        applyScannedGames({ games: [] });
        renderAddGameResults([]);
      });
  }

  function closeAddGameModal() {
    if (!addGameModal) {
      return;
    }

    addGameModal.classList.remove("is-open");
    addGameModal.setAttribute("aria-hidden", "true");
  }

  function manualAddGame() {
    setAddGameScanning(true);
    if (addGameStatus) {
      addGameStatus.textContent = "请选择游戏安装目录...";
    }

    return window.novaNative.call("game.add", { mode: "manual" })
      .then(function (response) {
        setAddGameScanning(false);
        if (response && response.cancelled) {
          renderAddGameResults(pendingAddGames);
          if (addGameStatus) {
            addGameStatus.textContent = "已取消手动添加";
          }
          return response;
        }

        applyScannedGames(response);
        renderAddGameResults((response && response.games) || []);
        return response;
      })
      .catch(function () {
        setAddGameScanning(false);
        if (addGameStatus) {
          addGameStatus.textContent = "手动添加失败，请确认目录是否包含支持的游戏";
        }
        renderAddGameResults(pendingAddGames);
      });
  }

  function confirmAddGames() {
    closeAddGameModal();
    renderGameCatalog();
    setActiveSection("library");
  }

  function normalizeUrl(value) {
    var text = (value || "").trim();
    if (!text) {
      return "";
    }

    if (/^https?:\/\//i.test(text) || /^\.\//.test(text)) {
      return text;
    }

    return "https://www.baidu.com/s?wd=" + encodeURIComponent(text);
  }

  function resolveUrl(value) {
    try {
      return new URL(value, window.location.href).href;
    } catch (error) {
      return value;
    }
  }

  function isLocalContentUrl(url) {
    return /^\.\//.test(url || "");
  }

  function loadContentFrame(url) {
    if (!contentFrame || !url) {
      return;
    }

    contentFrame.setAttribute("src", url);
  }

  function refreshContentFrame() {
    if (!contentFrame) {
      return;
    }

    var currentSrc = contentFrame.getAttribute("src") || contentFrame.src || "./pages/mxd_ingame.html";
    try {
      if (contentFrame.contentWindow && contentFrame.contentWindow.location) {
        contentFrame.contentWindow.location.reload();
        return;
      }
    } catch (error) {
      contentFrame.setAttribute("src", "about:blank");
      setTimeout(function () {
        contentFrame.setAttribute("src", currentSrc);
      }, 0);
      return;
    }

    contentFrame.setAttribute("src", currentSrc);
  }

  function openExternalPage(url) {
    var resolvedUrl = resolveUrl(url);
    if (window.cefQuery && window.novaNative) {
      window.novaNative.call("app.openExternal", { url: resolvedUrl })
        .catch(function () {
          window.open(resolvedUrl, "_blank", "noopener");
        });
      return;
    }

    window.open(resolvedUrl, "_blank", "noopener");
  }

  function openReferenceWindow(resolvedUrl, title) {
    if (!referenceBrowser || !referenceFrame || !resolvedUrl) {
      return;
    }

    currentReferenceUrl = resolvedUrl;
    if (referenceTitle) {
      referenceTitle.textContent = title || resolvedUrl;
    }
    referenceFrame.setAttribute("src", resolvedUrl);
    referenceBrowser.classList.add("is-open");
    referenceBrowser.setAttribute("aria-hidden", "false");
  }

  function closeReferenceWindow() {
    if (!referenceBrowser) {
      return;
    }

    referenceBrowser.classList.remove("is-open");
    referenceBrowser.setAttribute("aria-hidden", "true");
    if (referenceFrame) {
      referenceFrame.setAttribute("src", "about:blank");
    }
  }

  function refreshReferenceWindow() {
    if (!referenceFrame) {
      return;
    }

    var currentSrc = referenceFrame.getAttribute("src") || currentReferenceUrl;
    try {
      if (referenceFrame.contentWindow && referenceFrame.contentWindow.location) {
        referenceFrame.contentWindow.location.reload();
        return;
      }
    } catch (error) {
      referenceFrame.setAttribute("src", "about:blank");
      setTimeout(function () {
        referenceFrame.setAttribute("src", currentSrc);
      }, 0);
      return;
    }

    referenceFrame.setAttribute("src", currentSrc);
  }

  function openEmbeddedReference(url, title) {
    if (!url) {
      return;
    }

    var resolvedUrl = resolveUrl(url);
    loadContentFrame(resolvedUrl);
    setActiveSection("store");
    setTopSection("home");
  }

  function openReferenceChild(url, title) {
    if (!url) {
      return;
    }

    var resolvedUrl = resolveUrl(url);
    openReferenceWindow(resolvedUrl, title || resolvedUrl);
  }

  function renderDownloadTasks(tasks) {
    downloadTasks = tasks || [];
    if (!downloadList) {
      return;
    }

    if (!downloadTasks.length) {
      downloadList.innerHTML = '<p class="empty-panel">暂无下载任务。进入游戏详情后，可在可用资源位置创建下载任务。</p>';
      return;
    }

    downloadList.innerHTML = downloadTasks.map(function (task) {
      var progress = Math.max(0, Math.min(100, Number(task.progress || 0)));
      return '<article class="download-task">'
        + '<div><strong>' + escapeHtml(task.name || task.gameId || task.id) + '</strong><small>' + escapeHtml(task.state || "queued") + ' · ' + escapeHtml(task.sizeText || "") + '</small></div>'
        + '<span>' + progress + '%</span>'
        + '<div class="mini-progress"><i style="width:' + progress + '%"></i></div>'
        + '</article>';
    }).join("");
  }

  function refreshDownloadTasks() {
    window.novaNative.call("download.list", {})
      .then(function (response) {
        renderDownloadTasks((response && response.tasks) || downloadTasks);
      })
      .catch(function () {
        renderDownloadTasks(downloadTasks);
      });
  }

  function startDownloadTask(gameId) {
    return window.novaNative.call("download.start", { gameId: gameId || "mxd" })
      .then(function (response) {
        var task = response && response.task ? response.task : {
          id: gameId || "mxd",
          gameId: gameId || "mxd",
          name: "Demo 下载任务",
          state: "queued",
          progress: 0,
          sizeText: "33.9GB"
        };
        downloadTasks = [task].concat(downloadTasks.filter(function (item) {
          return item.id !== task.id;
        }));
        if (downloadState) {
          downloadState.textContent = task.state + " / " + task.sizeText;
        }
        renderDownloadTasks(downloadTasks);
        setActiveSection("downloads");
        return response;
      })
      .catch(function () {});
  }

  function launchGame(gameId) {
    window.novaNative.call("game.launch", { gameId: gameId })
      .then(function (response) {
        if (downloadState) {
          downloadState.textContent = response && response.launched ? "游戏已启动" : "启动入口已调用";
        }
      })
      .catch(function () {
        if (downloadState) {
          downloadState.textContent = "浏览器预览：无法启动本地游戏";
        }
      });
  }

  function runGameMenuAction(actionName) {
    var gameId = contextGameId || currentGameId;
    if (!gameId) {
      closeGameContextMenu();
      return;
    }

    if (actionName === "pin") {
      if (downloadState) {
        downloadState.textContent = "已置顶 " + (findGameById(gameId) || {}).name;
      }
      closeGameContextMenu();
      return;
    }

    if (actionName === "remove") {
      window.novaNative.call("game.remove", { gameId: gameId })
        .then(function (response) {
          if (response && response.games) {
            applyScannedGames(response);
          } else {
            var catalog = window.NovaGameCatalog || {};
            catalog.recentGames = getRecentGames().filter(function (game) {
              return game.id !== gameId;
            });
            window.NovaGameCatalog = catalog;
            renderGameCatalog();
          }
          closeGameDetail();
        })
        .catch(function () {});
      closeGameContextMenu();
      return;
    }

    if (actionName === "repair") {
      window.novaNative.call("game.repair", { gameId: gameId }).catch(function () {});
      closeGameContextMenu();
      return;
    }

    if (actionName === "open-install-dir") {
      window.novaNative.call("game.openInstallDir", { gameId: gameId }).catch(function () {});
      closeGameContextMenu();
      return;
    }

    if (actionName === "uninstall") {
      window.novaNative.call("game.uninstall", { gameId: gameId }).catch(function () {});
      closeGameContextMenu();
    }
  }

  document.addEventListener("click", function (event) {
    var gameMenuAction = event.target.closest("[data-game-menu-action]");
    if (gameMenuAction) {
      runGameMenuAction(gameMenuAction.getAttribute("data-game-menu-action"));
      return;
    }

    if (!event.target.closest("[data-role='game-context-menu']")) {
      closeGameContextMenu();
    }

    var sectionButton = event.target.closest("[data-section]");
    if (sectionButton) {
      setActiveSection(sectionButton.getAttribute("data-section"));
      return;
    }

    var panelClose = event.target.closest("[data-panel-close]");
    if (panelClose) {
      setActiveSection("store");
      return;
    }

    var gameAction = event.target.closest("[data-game-action]");
    if (gameAction) {
      var gameId = gameAction.getAttribute("data-game-id");
      if (gameAction.getAttribute("data-game-action") === "launch") {
        launchGame(gameId);
      } else {
        startDownloadTask(gameId);
      }
      return;
    }

    var gameEntry = event.target.closest("[data-game-entry]");
    if (gameEntry) {
      openGameDetail(gameEntry.getAttribute("data-game-id"));
      return;
    }

    var action = event.target.closest("[data-action]");
    if (action) {
      var actionName = action.getAttribute("data-action");
      if (actionName === "back-update") {
        runUpdateCheck();
      } else if (actionName === "demo-home") {
        showScreen("home");
        setTopSection("home");
        scanLocalGames();
      } else if (actionName === "scan-games") {
        scanLocalGames();
      } else if (actionName === "open-add-game") {
        openAddGameModal();
      } else if (actionName === "close-add-game") {
        closeAddGameModal();
      } else if (actionName === "manual-add-game") {
        manualAddGame();
      } else if (actionName === "confirm-add-games") {
        confirmAddGames();
      } else if (actionName === "focus-mxd-home") {
        setActiveSection("store");
        setTopSection("home");
        loadContentFrame("./pages/mxd_ingame.html");
        closeGameDetail();
      } else if (actionName === "close-game-detail") {
        closeGameDetail();
      } else if (actionName === "refresh-frame") {
        refreshContentFrame();
      } else if (actionName === "close-reference") {
        closeReferenceWindow();
      } else if (actionName === "refresh-reference") {
        refreshReferenceWindow();
      } else if (actionName === "open-reference-external") {
        openExternalPage(currentReferenceUrl || (referenceFrame && referenceFrame.getAttribute("src")));
      }
      return;
    }

    var nav = event.target.closest("[data-content-url]");
    if (nav) {
      var contentUrl = nav.getAttribute("data-content-url");
      if (isLocalContentUrl(contentUrl)) {
        loadContentFrame(contentUrl);
        setActiveSection("store");
      } else {
        openEmbeddedReference(contentUrl, nav.textContent);
      }
      return;
    }

    var button = event.target.closest("[data-native]");
    if (!button) {
      return;
    }

    var command = button.getAttribute("data-native");
    if (command === "download.start") {
      startDownloadTask("mxd");
      return;
    }

    window.novaNative.call(command, {}).catch(function () {});
  });

  document.addEventListener("contextmenu", function (event) {
    var gameEntry = event.target.closest("[data-game-entry]");
    if (!gameEntry) {
      closeGameContextMenu();
      return;
    }

    openGameContextMenu(event, gameEntry.getAttribute("data-game-id"));
  }, true);

  document.addEventListener("mousedown", function (event) {
    if (event.button !== 0 || event.target.closest("button, input, select, iframe")) {
      return;
    }

    if (event.target.closest("[data-drag]")) {
      window.novaNative.call("window.drag", {}).catch(function () {});
    }
  });

  if (searchForm) {
    searchForm.addEventListener("submit", function (event) {
      event.preventDefault();
      var query = searchInput ? (searchInput.value || searchInput.getAttribute("placeholder") || "") : "";
      var url = normalizeUrl(query);
      if (url) {
        openEmbeddedReference(url, query || url);
      }
    });
  }

  window.addEventListener("message", function (event) {
    var data = event.data || {};
    if (data.type === "nova-open-reference" && data.url) {
      openReferenceChild(data.url, data.title);
    } else if (data.type === "nova-download-start") {
      startDownloadTask(data.gameId || "mxd");
    }
  });

  window.addEventListener("nova-open-reference", function (event) {
    var detail = event.detail || {};
    openReferenceChild(detail.url, detail.title);
  });

  window.addEventListener("nova-download-start", function (event) {
    startDownloadTask((event.detail && event.detail.gameId) || "mxd");
  });

  window.NovaGameBox = {
    openReferenceChild: openReferenceChild,
    openAddGameModal: openAddGameModal,
    manualAddGame: manualAddGame,
    onNativeLoginSuccess: function () {
      showScreen("home");
      scanLocalGames();
    }
  };

  window.addEventListener("resize", resizeParticleCanvas);
  renderGameCatalog();
  renderDownloadTasks([]);
  cycleSearchPlaceholder();
  startAnimations();
  runUpdateCheck();
})();

(function () {
  var NEWS_URL = "https://news-my.web.sdo.com/UniInterface/data/mxd_news_list_ingame.ashx?timestamp=1778582133545";
  var SCROLL_URL = "https://news-my.web.sdo.com/UniInterface/data/mxd_news_scroll_ingame.ashx";

  function escapeHtml(value) {
    return String(value || "")
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;");
  }

  function normalizeData(news, scroll) {
    return {
      tabs: Array.isArray(news) ? news : [],
      scroll: Array.isArray(scroll) ? scroll : []
    };
  }

  function fallbackData() {
    var fallback = window.MxdNewsData || { tabs: [], scroll: [] };
    return normalizeData(fallback.tabs, fallback.scroll);
  }

  function fetchJson(url) {
    return fetch(url, { cache: "no-store" }).then(function (response) {
      if (!response.ok) {
        throw new Error("HTTP " + response.status);
      }
      return response.json();
    });
  }

  function loadLiveData(root) {
    var newsUrl = root.getAttribute("data-news-url") || NEWS_URL;
    var scrollUrl = root.getAttribute("data-scroll-url") || SCROLL_URL;

    return Promise.all([fetchJson(newsUrl), fetchJson(scrollUrl)])
      .then(function (results) {
        return normalizeData(results[0], results[1]);
      })
      .catch(function () {
        return fallbackData();
      });
  }

  function updateCanvasScale(root) {
    var viewportWidth = Math.max(1, window.innerWidth || 1280);
    var viewportHeight = Math.max(1, window.innerHeight || 730);
    var scale = Math.min(viewportWidth / 1280, viewportHeight / 730);
    root.style.setProperty("--mxd-scale", String(scale));
  }

  function emitReference(url, title) {
    if (!url) {
      return;
    }

    var detail = { url: url, title: title || url };
    if (window.parent && window.parent !== window) {
      window.parent.postMessage({ type: "nova-open-reference", url: detail.url, title: detail.title }, "*");
      return;
    }

    window.dispatchEvent(new CustomEvent("nova-open-reference", { detail: detail }));
  }

  function initMxdRoot(root) {
    var state = {
      data: fallbackData(),
      activeTab: 0,
      activeSlide: 0
    };
    var tabsRoot = root.querySelector("[data-role='news-tabs']");
    var listRoot = root.querySelector("[data-role='news-list']");
    var slideImage = root.querySelector("[data-role='slide-image']");
    var slideLink = root.querySelector("[data-role='slide-link']");
    var dotsRoot = root.querySelector("[data-role='slide-dots']");

    updateCanvasScale(root);
    window.addEventListener("resize", function () {
      updateCanvasScale(root);
    });

    function renderTabs() {
      tabsRoot.innerHTML = state.data.tabs.map(function (tab, index) {
        return '<a href="#" class="' + (index === state.activeTab ? "active" : "") + '" data-tab="' + index + '">' + escapeHtml(tab.title) + '</a>';
      }).join("");
    }

    function renderNews() {
      var tab = state.data.tabs[state.activeTab] || { data: [] };
      listRoot.innerHTML = tab.data.slice(0, 7).map(function (item) {
        var className = item.style === "RedStrong" ? "hot" : item.style === "BlueStrong" ? "blue" : "";
        return '<li class="' + className + '"><a href="' + escapeHtml(item.url) + '" data-open-reference data-title="' + escapeHtml(item.title) + '">' + escapeHtml(item.title) + '</a><time>' + escapeHtml(item.pubdate) + '</time></li>';
      }).join("");
    }

    function renderSlide() {
      var slide = state.data.scroll[state.activeSlide] || state.data.scroll[0];
      if (!slide) {
        return;
      }

      slideImage.src = slide.pic_url;
      slideLink.href = slide.jump_url;
      slideLink.setAttribute("data-title", slide.title);
      dotsRoot.innerHTML = state.data.scroll.map(function (_, index) {
        return '<a href="#" class="' + (index === state.activeSlide ? "active" : "") + '" data-slide="' + index + '"></a>';
      }).join("");
    }

    function renderAll() {
      if (!tabsRoot || !listRoot || !slideImage || !slideLink || !dotsRoot) {
        return;
      }

      renderTabs();
      renderNews();
      renderSlide();
    }

    root.addEventListener("click", function (event) {
      var tab = event.target.closest("[data-tab]");
      if (tab) {
        event.preventDefault();
        state.activeTab = Number(tab.getAttribute("data-tab"));
        renderTabs();
        renderNews();
        return;
      }

      var dot = event.target.closest("[data-slide]");
      if (dot) {
        event.preventDefault();
        state.activeSlide = Number(dot.getAttribute("data-slide"));
        renderSlide();
        return;
      }

      var link = event.target.closest("[data-open-reference]");
      if (link) {
        event.preventDefault();
        emitReference(link.getAttribute("href") || link.getAttribute("data-href"), link.getAttribute("data-title") || link.textContent);
      }
    });

    setInterval(function () {
      if (!state.data.scroll.length) {
        return;
      }
      state.activeSlide = (state.activeSlide + 1) % state.data.scroll.length;
      renderSlide();
    }, 4200);

    renderAll();
    loadLiveData(root).then(function (data) {
      state.data = data;
      state.activeTab = 0;
      state.activeSlide = 0;
      renderAll();
    });
  }

  document.querySelectorAll("[data-mxd-root]").forEach(initMxdRoot);
})();

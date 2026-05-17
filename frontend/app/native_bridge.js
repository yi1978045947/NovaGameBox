window.novaNative = {
  call(cmd, param) {
    const payload = JSON.stringify({
      id: `${Date.now()}-${Math.random().toString(16).slice(2)}`,
      cmd,
      param: param || {}
    });

    return new Promise(function (resolve, reject) {
      if (window.cefQuery) {
        window.cefQuery({
          request: payload,
          onSuccess: function (response) {
            try {
              resolve(response ? JSON.parse(response) : {});
            } catch (error) {
              resolve({ raw: response });
            }
          },
          onFailure: function (code, message) {
            console.error("Nova native command failed", cmd, code, message);
            reject({ code: code, message: message });
          }
        });
        return;
      }

      resolve(createBrowserPreviewResponse(cmd, param || {}));
    });
  }
};

function createBrowserPreviewResponse(cmd, param) {
  const catalog = window.NovaGameCatalog || {};
  const runtimeGames = Array.isArray(catalog.recentGames) ? catalog.recentGames : [];

  if (cmd === "app.checkUpdate") {
    return { hasUpdate: false, version: "browser-preview", channel: param.channel || "dev" };
  }

  if (cmd === "app.openExternal") {
    if (param.url) {
      window.open(param.url, "_blank", "noopener");
    }
    return { opened: Boolean(param.url), target: "browser-preview" };
  }

  if (cmd === "game.scan" || cmd === "game.list" || cmd === "game.add") {
    return { games: runtimeGames, source: "browser-preview" };
  }

  if (cmd === "game.launch") {
    return { launched: false, gameId: param.gameId, reason: "browser preview cannot launch local processes" };
  }

  if (cmd === "game.openInstallDir") {
    return { opened: Boolean(param.gameId), gameId: param.gameId, target: "browser-preview" };
  }

  if (cmd === "game.uninstall") {
    return { accepted: Boolean(param.gameId), gameId: param.gameId, target: "browser-preview" };
  }

  if (cmd === "game.remove") {
    return {
      games: runtimeGames.filter(function (game) {
        return game.id !== param.gameId;
      }),
      source: "browser-preview-remove"
    };
  }

  if (cmd === "download.list") {
    return { tasks: [] };
  }

  if (cmd === "download.start") {
    return {
      task: {
        id: param.gameId || "mxd",
        gameId: param.gameId || "mxd",
        name: param.gameId === "mxd" ? "冒险岛" : "Demo 下载任务",
        state: "queued",
        progress: 0,
        sizeText: "33.9GB"
      }
    };
  }

  if (cmd === "game.repair") {
    return { accepted: true, state: "queued", scope: param.gameId || "mxd" };
  }

  if (cmd === "social.party.create") {
    return { partyId: "party-preview", members: 1, state: "created" };
  }

  if (cmd === "social.invite.send") {
    return { accepted: true, delivery: "preview" };
  }

  if (cmd === "assistant.capture.open" || cmd === "assistant.diagnose") {
    return { accepted: true, mode: cmd.split(".").pop() };
  }

  if (cmd === "developer.manifest.validate") {
    return { valid: true, branch: "stable", manifest: "preview" };
  }

  if (cmd === "developer.release.preview" || cmd === "telemetry.report.preview") {
    return { accepted: true, channel: "preview" };
  }

  return {};
}

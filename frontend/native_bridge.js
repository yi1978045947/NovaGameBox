window.native = (() => {
  let nextId = 1;
  const pending = new Map();
  const listeners = new Map();

  function call(cmd, param = {}) {
    const id = String(nextId++);
    const payload = JSON.stringify({ id, cmd, param });

    return new Promise((resolve, reject) => {
      pending.set(id, { resolve, reject });

      if (!window.cefQuery) {
        pending.delete(id);
        reject(new Error("CEF bridge is not available"));
        return;
      }

      window.cefQuery({
        request: payload,
        onSuccess: (response) => {
          pending.delete(id);
          resolve(JSON.parse(response || "{}"));
        },
        onFailure: (_code, message) => {
          pending.delete(id);
          reject(new Error(message));
        }
      });
    });
  }

  function on(name, handler) {
    if (!listeners.has(name)) {
      listeners.set(name, new Set());
    }
    listeners.get(name).add(handler);
    return () => listeners.get(name).delete(handler);
  }

  function __emit(name, payload) {
    const group = listeners.get(name);
    if (!group) {
      return;
    }
    group.forEach((handler) => handler(payload));
  }

  return { call, on, __emit };
})();

<template>
  <main class="shell">
    <aside class="rail">
      <div class="brand">Nova</div>
      <button class="rail-button active">首页</button>
      <button class="rail-button">游戏</button>
      <button class="rail-button">下载</button>
      <button class="rail-button">社区</button>
    </aside>

    <section class="workspace">
      <header class="topbar">
        <div>
          <p class="eyebrow">背景页面</p>
          <h1>NovaGameBox</h1>
        </div>
        <button class="login-button" @click="openLogin">登录</button>
      </header>

      <section class="hero">
        <div class="hero-copy">
          <p class="eyebrow">启动器背景</p>
          <h2>Nova 游戏盒子背景界面</h2>
          <p class="summary">用于验证 CEF109 离屏渲染、DX11 合成和 SDK 登录覆盖层。页面作为浏览器底图，登录 SDK 作为上层 DX11 Overlay。</p>
          <div class="actions">
            <button @click="launchGame">启动游戏</button>
            <button class="ghost">查看更新</button>
          </div>
        </div>
      </section>

      <section class="content-grid">
        <article class="panel">
          <h3>公告</h3>
          <p>周末活动开启，北京专区登录可领取测试礼包。</p>
        </article>
        <article class="panel">
          <h3>下载状态</h3>
          <p>客户端资源完整，当前没有等待中的更新任务。</p>
        </article>
        <article class="panel wide">
          <h3>游戏库</h3>
          <div class="game-list">
            <div v-for="game in games" :key="game.id" class="game-item">
              <span>{{ game.name }}</span>
              <strong>{{ game.state }}</strong>
            </div>
          </div>
        </article>
      </section>
    </section>
  </main>
</template>

<script setup>
const games = [
  { id: 1, name: '传奇世界：默认节点', state: '可启动' },
  { id: 2, name: 'Mir3 测试服', state: '需更新' },
  { id: 3, name: 'Nova Demo', state: '已安装' }
];

function nativeCall(cmd, param = {}) {
  const payload = JSON.stringify({
    id: `${Date.now()}-${Math.random().toString(16).slice(2)}`,
    cmd,
    param
  });

  if (window.cefQuery) {
    window.cefQuery({
      request: payload,
      onSuccess: () => {},
      onFailure: () => {}
    });
  }
}

function openLogin() {
  nativeCall('login.open');
}

function launchGame() {
  nativeCall('game.launch', { gameId: 'background-demo' });
}
</script>

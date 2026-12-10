# Asteria Companion

Asteria 的浏览器扩展。当前提供拖图附加页面来源，名称及目录按后续浏览器功能扩展保留。

## 安装

适用于 Chrome、Microsoft Edge 等 Chromium 浏览器，无需 Tampermonkey。

1. 如果之前安装过“Asteria 页面来源”用户脚本，先将旧脚本停用。
2. 使用ZIP时先解压；源码可直接使用本目录。
3. 打开 `chrome://extensions` 或 `edge://extensions`，开启“开发者模式”。
4. 选择“加载已解压的扩展”，选中本目录，确认目录内直接包含 `manifest.json`。
5. 刷新已经打开的网页。需要时可将扩展固定到工具栏。

浏览器本地加载说明：[Chrome](https://developer.chrome.com/docs/extensions/get-started/tutorial/hello-world#load-unpacked)、[Edge](https://learn.microsoft.com/en-us/microsoft-edge/extensions/getting-started/extension-sideloading)。移动或删除加载目录会影响扩展，保留该目录。更新源码或替换文件后，在扩展管理页重新加载并刷新网页。

## 使用

点击工具栏图标打开面板。“拖图附加页面来源”默认启用，点击“已启用/已停用”切换并保存；同一浏览器配置中的已注入页面即时跟随。面板同时显示当前页面地址，不检测或宣称桌面端连接状态。

在支持的网页上将图片拖入新版 Asteria，来源保存完整页面 URL，包含查询参数和片段。重复文件追加去重的页面来源，失败重试保留来源；现有收藏不自动改写。扩展不主动发送收藏或打开 Asteria，也不修改图片资源地址。

通常记录可读取的顶层页面；跨域 iframe 无法访问顶层时记录图片所在文档。浏览器内部页、网站主动禁止拖动、blob/data 图片和依赖浏览器登录态的独立下载仍受原有限制。若浏览器限制了此扩展的网站访问，需要允许目标网站运行扩展。

权限仅 `storage`（本地开关）和 `activeTab`（用户打开面板时读取当前页）；内容脚本匹配HTTP/HTTPS网页。不读浏览历史，不请求网络，不监听剪贴板，无后台常驻服务。界面沿用桌面默认主题，未自动同步桌面自定义配色。

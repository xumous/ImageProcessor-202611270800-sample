// =============================================================================
// preload.js —— 渲染进程与主进程之间的安全桥
// 作者：徐某
// 说明：只暴露必要的文件对话框与保存能力，渲染进程拿不到 Node 的 fs，
//       这样即使加载了恶意图片也破坏不了系统文件。
// =============================================================================
const {contextBridge, ipcRenderer} = require("electron"); // Electron 桥

contextBridge.exposeInMainWorld("xuApi", {
    // 打开文件对话框。
    openFiles: () => ipcRenderer.invoke("xu-open-files"),
    // 打开文件夹。
    openFolder: () => ipcRenderer.invoke("xu-open-folder"),
    // 保存单个文件。
    saveFile: (payload) => ipcRenderer.invoke("xu-save-file", payload),
    // 批量保存。
    saveBatch: (payload) => ipcRenderer.invoke("xu-save-batch", payload),
    // 打开外部链接。
    openExternal: (url) => ipcRenderer.invoke("xu-open-external", url),
    // 版本信息。
    version: () => ipcRenderer.invoke("xu-version")
});

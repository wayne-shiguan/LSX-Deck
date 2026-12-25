# 版本记录

已发布的历史标签由各阶段源码快照整理而成，共用公开的配置方式和应用标识。它们保留版本间的功能差异，编译与安装请优先使用最新版本。私人配置和打包好的本机应用未纳入历史。

| 标签 | 主要变化 |
| --- | --- |
| [v3.3.0](https://github.com/wayne-shiguan/LSX-Deck/tree/v3.3.0) | 短时卡顿补发、断线有限重连、电平表绘制保护。新增双针滚轮微调和红心取消。暂时收起菜单栏五键。极光绿配朱红键帽，另有荧光橘，两套保留原彩应用图标。 |
| [v3.2.0](https://github.com/wayne-shiguan/LSX-Deck/tree/v3.2.0) | 菜单栏显示实时歌名，可直接使用五个播放和反馈键。点开歌名也能用双排按键、总开关和音量。主调音台在红心与垃圾桶之间显示曲名和播放状态。 |
| [v3.1.1](https://github.com/wayne-shiguan/LSX-Deck/tree/v3.1.1) | 上排独立切歌与播放，下排红心、播放器小屏和垃圾桶。无线缓冲放到音箱音量下方，保持 466 × 474 点。等待 Mac 启动首次分流时，面板仍能操作。 |
| [v3.1.0](https://github.com/wayne-shiguan/LSX-Deck/tree/v3.1.0) | 五键横排。识别实际发送的网易云或 Mac「音乐」，增设只收藏和不喜欢后跳过，播放器权限按需开启。 |
| [v3.0.1](https://github.com/wayne-shiguan/LSX-Deck/tree/v3.0.1) | 修正网易云暂停后面板更新滞后。 |
| [v3.0.0](https://github.com/wayne-shiguan/LSX-Deck/tree/v3.0.0) | 三键播放控制，缓冲改为 305、380、520 ms，停用易出现爆音的 275 ms 档。 |
| [v2.3.0](https://github.com/wayne-shiguan/LSX-Deck/tree/v2.3.0) | 精简重复按钮，整机分流使用左右开关。 |
| [v2.2.0](https://github.com/wayne-shiguan/LSX-Deck/tree/v2.2.0) | 经典双色、琥珀橘和分档缓冲。 |
| [v2.0.0](https://github.com/wayne-shiguan/LSX-Deck/tree/v2.0.0) | 紧凑调音台、通道增益、实体音箱音量与电平。 |
| [v1.0.0](https://github.com/wayne-shiguan/LSX-Deck/tree/v1.0.0) | 初版应用分流与独立同步监看。 |

## 比较与回退

查看任意两个版本之间的变化，例如 [从横排到双排](https://github.com/wayne-shiguan/LSX-Deck/compare/v3.1.0...v3.1.1)。本地可使用 `git diff v3.1.0 v3.1.1 -- src`。如需查看旧代码，用 `git worktree add --detach ../LSX-Deck-3.0.1 v3.0.1` 创建单独的工作目录，保留当前修改。旧版本的构建脚本可能不适用于云同步目录。

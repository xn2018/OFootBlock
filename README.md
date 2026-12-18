# OFootBlock

Skyrim SE 1.5.97 的 SKSE 插件（基于 CommonLibSSE-NG）。进入 OStim 场景时，它会锁定角色的脚与脚趾骨骼旋转，
使场景动画只驱动身体其余骨骼，而不改变脚部姿势。

## 功能

- 进入 OStim 场景（`ofb_thread_start`）时为场景角色建立脚部参考姿势；场景结束（`ofb_thread_end`）时释放。
- 每帧在动画写入之后、场景图计算世界变换之前恢复参考旋转（`Actor::Update` / `PlayerCharacter::UpdateAnimation` +
  `NiNode::UpdateDownwardPass`），同一帧生效。
- 参考姿势按以下顺序选取，日志会记录每个角色的来源与数量：
  1. **干净空闲站姿缓存**：角色不在场景中且静止站立 ≥0.3 秒时，持续缓存其脚/脚趾局部旋转。进入场景时直接使用
     进入前的空闲姿势，避免"第一帧已经带有场景动作"的问题。
  2. **骨架绑定姿势（bind pose）**：若还没有空闲姿势缓存（例如读档后立刻进入场景），从种族默认骨架 NIF
     （`TESRace::skeletonModels`）读取脚/脚趾的绑定旋转作为干净回退。
  3. **当前姿势**：以上都不可用时退回旧行为，在场景开始时抓取当前旋转。
- 每个角色单独保存参考旋转与骨骼节点，多角色场景互不覆盖。
- 针对不同角色（不同骨架/体型）与骨骼节点重建（3D 重载）做了自动重绑。
- **只对女性角色生效**：男性角色不会进入场景冻结表，也不参与空闲姿势采样，继续播放正常的脚部动画。

## MCM 菜单（SkyUI）

插件 ESP 新增任务 `OFootBlockMCMQuest`，脚本 `OFootBlockMCM` 提供以下选项：

| 选项 | 取值 | 默认 |
| --- | --- | --- |
| 组合键 1 | 任意键盘/鼠标按键（SkyUI 按键映射） | 左 Shift (42) |
| 组合键 2 | 任意键盘/鼠标按键 | F6 (64) |
| 冻结目标 | 仅玩家 / 场景所有角色 | 场景所有角色 |
| 冻结骨骼 | 脚骨 / 脚趾骨 / 脚骨和脚趾骨 | 脚骨和脚趾骨 |

- 快捷键为两键组合：两个按键同时按下（先后顺序不限）才切换总开关；游戏内会提示 ON/OFF。
- 设置修改后立即生效，并持久化到 `Data/SKSE/Plugins/OFootBlock.ini`（MO2 下通常会写入 overwrite）。
- 冻结只对女性角色生效（性别判断来自 `ActorBase::IsFemale`）；在女性角色范围内，冻结骨骼与目标完全由 MCM 选项控制。
- 依赖 `SkyUI`（MCM）；Papyrus 桥接脚本为 `OFootBlockAPI`，通过 SKSE Papyrus 接口调用原生函数。

## 本地化

- MCM 脚本 `OFootBlockMCM.psc` 中所有可见文本都先赋给变量（默认值为英文），再通过
  `OFootBlockAPI.GetLocalizedText(key, defaultText)` 从本地化文件覆盖，因此新增语言不需要改脚本。
- 本地化文件默认位于 `Data/Interface/Localization/OFootBlock_en.txt`，格式为 `Key=Text`（UTF-8；
  也接受 Skyrim 风格的 `$Key<TAB>Text`，`#`/`;`/`//` 开头为注释）。
- 插件按游戏 `sLanguage` 选择 `OFootBlock_<lang>.txt`（如 `en`、`de`、`zh` 等），找不到时回退 `OFootBlock_en.txt`，
  再找不到则使用脚本内置英文默认值；热键开关提示文本也使用同一文件中的 `NotifyFreezeOn/NotifyFreezeOff`。
- 本地化文件与脚本一起部署：工程 `data/Interface/Localization/`、MO2 模组 `Interface/Localization/`、
  游戏 `Data/Interface/Localization/`。

## 构建

- 使用 CMake；依赖仅需 `spdlog`、`directxtk`、`directxmath`、`rapidcsv`（见 `vcpkg.json`）。
- 本机环境只有 VS 2026（无 VS 2022 生成器），且 vcpkg 的 VS2026 工具链探测不可用；本次使用了本机已有的
  `x64-windows-static-md` 依赖树（OStimNG 的 CommonLibVR build 产物）作为 `CMAKE_PREFIX_PATH` 进行手工配置构建：

```powershell
cmake -S . -B build/manual -G "Visual Studio 18 2026" -A x64 -DBUILD_TESTS=OFF `
  -DCMAKE_PREFIX_PATH=<vcpkg_installed/x64-windows-static-md> `
  -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL `
  -DCMAKE_CXX_FLAGS="/permissive- /Zc:preprocessor /EHsc /utf-8 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /DUNICODE /D_UNICODE"
cmake --build build/manual --config Release --parallel
```

- Papyrus 脚本使用 Creation Kit 自带的 `PapyrusCompiler.exe` 编译（若脚本源码中包含非 ASCII 字符，源文件需保存为 UTF-8 with BOM；当前 MCM 脚本只含英文默认值，本地化文本在 txt 文件中）。

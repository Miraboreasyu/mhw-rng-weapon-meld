# 武器炼金 / Weapon Meld 0.4.0

Choose the weapon type or exact weapon for Safi'jiiva and Kulve Taroth melding at the Elder Melder. This plugin targets Monster Hunter: World – Iceborne on Steam 15.23 (build 15539686). It does not change the material cost or how the game advances its saved RNG seeds.

Install [Stracker's Loader](https://www.nexusmods.com/monsterhunterworld/mods/1982) and [MIRA](https://www.nexusmods.com/monsterhunterworld/mods/8997) separately. The plugin DLL belongs at `nativePC/plugins/mhw_rng/rng_weapon_meld.dll`. Type `wmeld help` in MIRA's console. In game chat, use the default `$rng` prefix shown below.

本插件用于在炼金婆婆处指定冥赤龙及绚辉龙的武器类型或具体武器。由游戏照常扣除材料、发放武器并保存。MIRA 控制台中可省略下表的 `$rng` 前缀。指定出货前，先用 `selective` 切换到 Selective 模式。

## 常用命令 / Quick start
先写配方：`safi` 冥赤龙之炼金术 / Safi Alchemy；`kt` 同时查询两种绚辉；`kt1` 金色炼金术 / Kulve Alchemy；`kt2` 皇金炼金术 / Kjárr Alchemy（繁中「帝王金鍊金術」）。**不再接受旧版操作在前的写法，也不接受旧别名 `kulve`。** 旧命令和拼写错误不会取消当前规则。

| 要做什么 | Command |
|---|---|
| 看赤龙或绚辉能出哪些种类 / List available types | `$rng wmeld safi list` 或 `$rng wmeld kt list` |
| 查该配方大剑的 ID 和原版武器名，第 2 页 / Weapon IDs and names | `$rng wmeld safi list gs 2` |
| 合并查看两种绚辉弓（每个 ID 标出适用配方） | `$rng wmeld kt list bow` |
| 只锁接下来 3 把的种类，不给具体 ID / Next three great swords, any weapon ID | `$rng wmeld safi next gs --count 3` |
| 精确指定接下来 3 把为 ID 251（原版简中赤龙断绝剑·爆破） | `$rng wmeld safi next gs 251 --count 3` |
| 只指定下一把 / One result (count defaults to 1) | `$rng wmeld safi next gs 251` |
| 两种绚辉里，只在实证能出该目标的配方生效 | `$rng wmeld kt next bow --count 2` |
| 只观察一次正常武器生成 / Watch one original result | `$rng wmeld kt2 watch` |
| 看锁定目标、剩余把数及最新结果，或立即取消 | `$rng wmeld status`、`$rng wmeld off` |
| 查看帮助 / Examples & help | `$rng wmeld help` |

省略武器 ID = **只锁种类**；类型后面可直接接清单中的十进制 ID；`--count N` 是把数，默认 1，正整数 1–4294967295。也接受 `--count=N`。未新增按名字设定；ID 和武器名一同显示，每页四行。可通过 Tab 补全配方、操作、种类及 `--count`。

**如何计数。** 计的是符合的**生成槽**，不是开菜单次数，也不是放入装备箱次数。同一批最多三把，可以跨批次；原版自然命中也算一个。错误配方、未能证明的候选、冲突、未知上下文，以及不符合的/重复的回调不消耗次数。数量用完后自动停手，下一槽照常。`kt next` 对每一条绚辉配方单独预检；若只有一条可行，会明确提示只在该条生效。不要把另一条的无控制出货误认为目标被消耗。材料仍由原版扣除。

**挂起规则的变化。** 新规则预检成功才替换老规则；输错、非法次数、池外目标会保留老规则。新 watch 替换旧 target，off 立即取消；正在进行但来自旧规则的回调不能扣新规则。清除 MIRA 规则、改变种子/epoch、恢复状态或离开所需引擎模式会取消相应控制；切换 MIRA 语言不会扣次数或清空目标。热重载或退游戏不会持久化目标。list 不要求模式；watch 可用 ObserveOnly/Selective；next 要求 Selective，插件不替你切换。无会话或玩家检测。

**Language.** Help, status, errors, target summaries and type names follow MIRA's current language (`$rng lang zh` / `$rng lang en`). Chinese uses Simplified Chinese; other unsupported locales fall back to English. Weapon *names* independently follow the game’s loaded language/translation resources. There is no second plugin-language switch.

武器类型 0–13：`gs sns db ls hammer hh lance gl sa cb ig bow lbg hbg`（大剑、片手剑、双剑、太刀、大锤、狩猎笛、长枪、铳枪、斩斧、盾斧、操虫棍、弓、轻弩、重弩）。

## 名称从哪里来
- 实际采纳的是该配方正权重候选的「分支 + 武器类型 + 基础 ID」，名称按游戏 UI 的「类型 + 基础 ID」解释。同类型可能有多把名字相同但 ID 不同的武器，所以始终保留数字。
- 示例：在所核对的原版 15.23 配方和简中 GMD 中，赤龙大剑列表为 244–252。244 是「赤龙断绝剑·水」，251 是「赤龙断绝剑·爆破」，252 是「赤龙断绝剑·火」。这些不是消息行号；还存在不在此配方中的同名武器。若实装了翻译 MOD、或游戏用另一种语言，显示的是实际已载入的游戏文本，不强行套用上述中文或属性标签。
- 15.23 炼金界面在 0x14110C730 读取本次类型和本地 ID，给 0x140B8B880，再调 0x14197E4C0 `sResidentData::getWeaponName(wpType, wpId)`。插件只在 list 或 status 渲染时，按相同的数据路径只读取名：近战数据行消息字段 +0x44（双刀保留原版三条可选覆盖），远程 +0x4A；GMD 资源按 0x30+类型选，再核对消息表长度，取一条 UTF-8 文本。没有调用游戏函数、没有改 RNG 回调、没有复制整套游戏语料、没有新增联网/玩家判断。没有全局名字缓存，语言变更后下一次查询使用新内容。
- 如果仅查名的指纹不符、消息表未就绪、名字为空/过长/非法，继续显示数字 ID，原有出货控制不因此关闭。status 中具体目标及最近结果带名；未指定具体 ID 的全类型目标保持为通配符。使用四行分页减少中文挤压。

## 它如何兑现“种子正常推，出货按指定”
- 无指定或配方不匹配时保留原抽；自然命中时只消费一个目标名额，不修改抽数。异常、缺表或冲突时原样返回，不扣名额。新命令只有通过预检后才原子替换已有规则。
- 有指定：先在当前配方的两级正权重表上验证一个能产生目标的输入，保存到插件自己的内存。该槽中让游戏先执行原随机抽取，再向原版武器选择器交符合要求的返回值；它继续用原规则生成武器。热路径优先从本次原抽附近取样，必要时用已验证的备用值。不会凭空造池外武器。
- MIRA 原版的 FilterVanilla 会把替换值同时镜像到**本次栈上的私有 RNG** 的末字；这里明确接受这一行为。保存中的三个持久种子不是这个实例；插件不读取或回写它们。即便返回值碰巧是 0，MIRA 对临时末字的非零兜底也不参与持久步进。
- 15.23 的 uGUIMaka 跳表 0x141111B40 仅 mode 6 调用武器产出函数 0x141105AF0。唯一改值回调观察的私有 nrand 位于 **返回 RVA 0x01105C5B**。分支 0 经 0x1418BCFA0 使用 cEm104 两张表的 15 列；分支 1/2 经 0x1418BD3C0 使用 cEm117 两张表的 5 列。两者均先抽列再抽行。不挂共享选择器、报酬鉴定、珠子、铁匠铺觉醒强化或武器回收。
- 无论临时返回值和后续武器字段如何，两分支在 **0x141105D0A** 汇合；游戏重新取选定的 cUserData 指针并只传原配方号，再调 **0x14135DAD0**。该函数从存档对象偏移 **+0x26A3FC / +0x26A540 / +0x26A544** 取此分支旧值，在另一个栈帧独立构造 RNG 并按原版抽一次，只写回同一字段。正常产出每把走一次。受控临时实例及武器结果均不是参数；本插件不钩该函数及其内部任何调用，也不去恢复或冻结种子。源码附逐指令与 A/B 验证。
- 只使用当前本地进程的只读配方数据和 MIRA 决定结构。独立插件不读取会话/玩家信息，不发送武器结果。MIRA 核心已有的改值标记机制保持原样。需通过 11 段游戏指纹及对象结构校验。其他游戏版本或改了这些代码的插件将导致拒绝加载/启用，未额外证明的配方不接管。

15.23 中，0x1410FED00 从 NPC 菜单三槽取武器类别与 ID，调用 0x1416B4330；后者从 `getSelectedSave()` 找本角色的装备位置。赤龙的后续字段写入该角色装备记录。它不是任务共享结算。本插件不修改发放函数、联机协议或 MIRA 核心。


## Standalone build / 独立构建

From the repository root in an **x64 Native Tools Command Prompt for VS 2022** (MSVC, Desktop development with C++ and a Windows SDK), run:

```bat
build_standalone.bat
```

Output: `build\standalone\rng_weapon_meld.dll`. No game files, Python, Ninja, other repositories or deployment steps are needed for this build. The vendored [MIRA SDK header](include/mhw_rng_api.h) is covered by its [upstream MIT notice](THIRD_PARTY_NOTICES.md).

在 VS 2022 的 **x64 Native Tools 命令提示符**中进入本仓库根目录，执行上面的命令即可。编译只需要 MSVC 和 Windows SDK，不会安装到游戏目录。

### Optional offline checks / 可选离线测试

Set `MHW_TEXT_BIN` to your own unpacked Steam 15.23 `.text` file (48,304,640 bytes, not the game executable). The file is not distributed here. The C++ fixture loads the freshly built DLL in a mock host, not in the game. The separate Python seed-flow check requires Python 3 and the `capstone` package.

```bat
build_standalone.bat --test
python -B tests\native_seed_flow.py
```

测试前，请将环境变量 `MHW_TEXT_BIN` 指向自备的 15.23 版 `.text` 数据文件。第一条命令重新编译并在模拟宿主中测试 DLL，第二条单独运行种子步进对照，需要 Python 3 和 Capstone。两者都不启动游戏，也不代表游戏内实测。

## Workspace integration / 原工作区构建与验证

以下工具依赖外部开发工作区，不是独立构建的前置条件：

- 原有 `build.bat` 依赖同级的 MIRA SDK、上层工作区的 `tools/build.bat`、专用构建清单和 MSVC + Ninja。`sync_sdk.bat` 默认从同级 MIRA 更新头文件，也可通过 `MHW_RNG_SDK_DIR` 指定 SDK 目录。
- `build.bat --test` 编译 DLL、测试模拟 MIRA 入口，再以 Python + Capstone 执行机器码 A/B。脚本优先使用 `MHWQ_PYTHON` 指定的解释器，否则运行 PATH 中的 `python`。外部游戏数据可通过 `MHW_TEXT_BIN` 指定，默认取工作区的 `mhw_semantic/index_final/text_1523.bin`。
- 实际 DLL 回归覆盖三种配方、类型或精确 ID、跨批次和同批多个槽、自然命中、错误和池外输入、混合配方归属、中英文及切语言、显示名称/回退、off/重设、重复回调，以及八个并发回调争四个剩余名额。独立原始指令解释器测试三条持久种子、所有非空覆盖掩码（含整批替换和中间自然出货）、批量 1/2/3；99 组 A/B、252 个槽位步进，持久种子轨迹逐步相同且正常推进。模拟资源/清单与锁不等于实机验收。
- 发布包只包含 `nativePC/plugins/mhw_rng/rng_weapon_meld.dll`。原 0.3.x 归档和 MIRA 核心不变。

## 维护入口（外部版本仍为 0.4.0）

```text
include/
  mhw_rng_api.h                  仓库自带，原工作区可用 sync_sdk.bat 更新
  weapon_meld/
    cli/                         命令模型、控制台接口
    rng/                         武器池、选择算法、并发规则
    game/                        15.23 内存读取、配方及名称接口
    plugin/                      Runtime 与宿主回调声明
src/
  cli/                           解析、命令、列表、展示
  rng/                           RNG 前置、后置和观察回调
  game/                          15.23 配方与 GMD 名称
  plugin/                        DLL 装卸与 ABI 注册
tests/                           模拟宿主、回归及差分
tools/                           源码归档
```

| 改动目的 | 从这里读 |
| --- | --- |
| ABI 注册、部分初始化回滚与卸载 | `src/plugin/plugin.cpp` 独占一个 `Runtime`；通过 MIRA 的 `userData` 把它传给注册的处理函数，不为每个模块造一个全局。 |
| 改 CLI 或提示 | `src/cli/cli_parser.cpp` 只解析，不读游戏、不改状态；`src/cli/commands.cpp` 执行命令；`src/cli/catalog_command.cpp` 读取正权重候选、合并配方和分页；`src/cli/console_view.cpp` 负责帮助、状态、错误及数字名称回退。 |
| 追一次原抽 | `src/rng/draw_callbacks.cpp`：`beforeDraw → afterDraw → handleTarget → RuleBook::consume`。线程本地票据把原抽和后置回调绑定。游戏资源与宿主服务都不在规则锁内访问。 |
| 计数或并发 | `include/weapon_meld/rng/rule_state.h` 是唯一规则所有者。命令先在锁外预检，再用先前的 epoch 提交；代数过期不能覆盖新命令。扣一次和决定该槽返回值同一个临界区。 |
| 判断一把武器能否生成 | `include/weapon_meld/rng/weapon_pool.h` 定义值类型，`include/weapon_meld/rng/planner.h` 只做加权分布和抽数搜索；这层不依赖 Windows、MIRA 或游戏布局。 |
| 核对 15.23 数据或名称 | `src/game/native1523.cpp` 验证私有 NPC 槽、复制配方权重；`src/game/weapon_names.cpp` 读当前语言名字；两者共用 `include/weapon_meld/game/native_memory.h` 的受限读取与指纹验证。 |
| 验证维护改动 | `tests/test_selection.cpp` 是独立标量参照；`tests/mock_host.*` 提供模拟 MIRA 和合成资源；`tests/dll_scenarios.cpp` 将其用于列表、名称、配方、计数/并发和中英文场景。 |

旧根目录下的自有 C++ 文件已全部移走，没有转发头和重复源码。编译器只把 `include/` 作为项目头搜索目录；`#include "weapon_meld/<功能>/…"` 明示模块依赖。同步自 MIRA 的 `include/mhw_rng_api.h` 保持原路径，自有头文件均为本插件的内部接口，不代表新增对外 ABI。维护格式见 `.clang-format`。

在原工作区中，`python -B tests/compare_release.py` 会用指定哈希的原始 0.4.0 归档做严格差分，默认路径是 `build/weapon_meld_control-0.4.0.zip`，可传 `--baseline 路径`。它使用工作区构建的 `build/test_weapon_meld.exe` 和 `build/rng_weapon_meld.dll`，不会自动选择独立构建产物。基线归档不在仓库内。模块化重构时的 1,825 条记录逐字节一致；此后已改写帮助文本，当前源码与原始版做全文对比会检测到这一预期差异。并发测试只验证不超发，不假设线程完成顺序。

仅在原工作区中创建包含当前目录结构的源码备份：在项目目录运行 `python -B tools/package_source.py 文件名.zip`。输出只在 `build/`，同名文件不会被覆盖。源码包包含自有头、实现、模拟测试、专用 manifest 和重建说明；不含 SDK、游戏数据/二进制或发布 DLL。运行 ZIP 仍只放游戏实际加载的 DLL。

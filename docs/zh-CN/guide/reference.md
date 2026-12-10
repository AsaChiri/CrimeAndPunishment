# 参考

本文列出 CnP API 的数据格式、表达式和事件。文件的结构，包括必填的键和默认值，以[定义](../../../CrimeAndPunishment/schemas/definitions.schema.json)和[法律](../../../CrimeAndPunishment/schemas/law.schema.json)的
JSON Schema 为准；函数见 [`CnP.psc`](../../../CrimeAndPunishment/papyrus/CnP.psc) 和 [`CnP/API.h`](../../../CrimeAndPunishment/include/CnP/API.h)。文中用语的定义见[概念](../../design/01-concepts.md#2-terms)。

## 文件

```text
Data/SKSE/Plugins/CrimeAndPunishment/
├── Definitions/<mod>/*.json   一个模组的定义，可任意拆分
└── Laws/<name>.json           法律文件：模组带来的、他人分享的和导出的
```

- **文件格式为带注释的 JSON**。加上 `"$schema"`，即可在编辑器中检查文件。
- **ID** 的格式为 `namespace:name`，例如 `skyrim:theft`。标签、字段和参数是普通名称，所以标签不含冒号。ID 和其他所有名称都不区分大小写。
- **Form** 写作 `0x123~Plugin.esp`，即插件内的 FormID，所以 `0x800~MyMod.esp` 对轻量插件同样有效。装有 powerofthree's Tweaks 时，也可以写
  EditorID。装有 MergeMapper 时，已合并到另一插件中的插件，其 Form 会在合并后的插件中找到。游戏中生成的 Form 无法指定。
- **以 `=` 开头的文本是[表达式](#表达式)**。其他文本都是字面值。
- **`when`** 在其表达式不为 0 时成立。**`conditions`** 是 Creation Kit 条件，写作 `Subject Function Param [Param] Op Value [AND|OR]`，函数不接受的参数写
  `NONE`，例如 `"Self IsGuard NONE == 1"`；须全部成立。两者都给出时，两者都须成立。
- **标题、显示名和说明**是文本，或翻译文件 `Interface/Translations/<name>_<LANGUAGE>.txt` 中的 `$KEY`；其中 `<name>` 是定义所在文件夹的名称，或法律文件的名称（[翻译](modding.md#翻译)）。

## 定义

定义是模组提供的内容，在游戏启动时读取。每个 ID 在所有模组中只能定义一次，所以每个模组都在自己的命名空间中定义自己的 ID。定义文件不符合其 Schema，或指定了不存在的任务、别名或
Form 时，CnP 会在本次游戏中停止运行，并在菜单中列出错误。

| 类别 | 定义的内容 | 处理者 |
| --- | --- | --- |
| `crimes` | 可以举报的内容：字段和标签 | 无 |
| `encounters` | NPC 找上玩家时发生的事：任务、执法者别名、时限、参数和回应 | 该任务 |
| `punishments` | 判决可以判处的内容：参数，以及它的要求 | 一个任务，或内置处理者 |
| `presenters` | 羁押和量刑如何进行：任务、时限、参数，用到执法者时还有执法者别名 | 该任务 |

处理者是一个运行中的任务，它的脚本接收 [CnP 的事件](#处理者)。处理者以其 Form 指定，例如 `"handler": "0x800~MyMod.esp"`。

```jsonc
{ "crimes": {
    "talos:worship": { "title": "$Talos_Worship", "tags": ["heresy"], "fields": { "shrine": "form" } } },

  "encounters": {
    "ambush:roadside": {
      "title": "$Ambush_Roadside",
      "handler": "0x800~CnPExampleAmbush.esp",
      "alias": "Ambusher",
      "timeoutHours": 72,
      "params": { "gang": "int" },
      "responses": {
        "ambush:fight": { "label": "$Ambush_Fight", "description": "$Ambush_Fight_Desc" },
        "ambush:run":   { "label": "$Ambush_Run", "description": "$Ambush_Run_Desc" } } } },

  "punishments": {
    "labor:service": { "title": "$Labor", "params": { "days": "int" }, "handler": "0x800~Labor.esp",
                       "requires": "=offender.av('Health') >= 50" } },

  "presenters": {
    "magistrate:court": { "title": "$Magistrate_Court", "handler": "0x800~CnPExampleMagistrate.esp", "alias": "Bailiff",
                          "timeoutHours": 24, "params": { "courtroom": "form" } } } }
```

- **参数**的类型为 `int`、`float`、`bool`、`string` 或 `form`。参数的值由法律设定：遭遇的参数在启动它的执法规则中设定，回应的参数在法律中该遭遇的条目里设定，宣判的参数在每个辖区中设定，刑罚的参数在判处它的法条、修正或折算中设定。
- **`requires`** 说明此刻执行刑罚需要具备什么，例如罚金需要足够的金币。宣判可以查询它（`MeetsRequirement`）；它不成立时，CnP 仍会开始执行该刑罚，再由处理者报告其失败。
- **CnP 自己的定义**是引擎的刑罚 `skyrim:fine`、`skyrim:confiscation` 和 `skyrim:jail`，由内置处理者 `cnp:fine`、`cnp:confiscation` 和 `cnp:jail`
  执行；以及罪行 `skyrim:jail_escape`，玩家逃出引擎的监狱时由 CnP 举报（[builtin-definitions.json](../../../CrimeAndPunishment/src/core/data/builtin-definitions.json)）。模组的刑罚可以指定内置处理者，并给出该处理者读取的参数：这样的刑罚是独立的一种刑罚，与 CnP 的刑罚分开合并。
- **引擎的罪行**由 Vanilla Reports 定义（[crimes.json](../../../mods/VanillaReports/SKSE/Plugins/CrimeAndPunishment/Definitions/VanillaReports/crimes.json)）：`skyrim:theft` 和
  `skyrim:horse_theft`（标签为 `property`，带有物品、数量、单价和物主）；`skyrim:pickpocket`（`property`）；`skyrim:assault` 和
  `skyrim:murder`（`violent`）；`skyrim:trespass`、`skyrim:werewolf`、`skyrim:disturbing_the_peace` 和 `skyrim:obstruction`。

## 法律

法律是玩家的配置，随存档保存；法律文件包含一部法律，或要合并进法律的部分内容。法律由以下几部分组成：

| 部分 | 内容 |
| --- | --- |
| `crimes` | 每个已安装的罪行是否关闭 |
| `jurisdictions` | 每个犯罪阵营的法条、执法规则、宣判、遗忘与共享的内容，以及辖地 |
| `encounters` | 每种遭遇有哪些回应可以使用、何时可用，以及用什么参数 |
| `modifiers` | 可以改变判决的修正，以及它们何时可用 |
| `punishments` | 每种刑罚的顺序、参数如何合并，以及它的折算 |

### 罪行

只要有模组定义某个罪行，且法律没有关闭它，该罪行就是登记的；只有登记的罪行才接受举报。以自己的方式举报偷窃的模组会定义自己的罪行，再由法律关闭
Vanilla Reports 的偷窃：

```jsonc
{ "crimes": { "skyrim:theft": { "off": true } } }
```

此前记录的内容保持不变。

### 辖区

```jsonc
{ "jurisdictions": {
    "skyrim:whiterun": { "faction": "CrimeFactionWhiterun",
                         "presenter": "magistrate:court", "presenterParams": { "courtroom": "0xDD050~Skyrim.esm" },
      "forget": { "petty": { "match": { "tags": ["property"] }, "afterDays": 7, "while": "=away()" } },
      "share":  { "allies": { "match": { "tags": ["violent"] }, "with": ["skyrim:haafingar", "skyrim:reach"], "afterDays": 2 } } },
    // 辖区 skyrim:haafingar 会立刻得知帝国军团的罪行。
    "skyrim:legion": { "faction": "CrimeFactionImperial", "presenter": "guards:conversation",
                       "share": { "solitude": { "with": ["skyrim:haafingar"] } } } } }
```

- **每个辖区指定自己的犯罪阵营**，且不能与其他辖区相同；辖区还包含自己的法条和执法规则。向没有辖区的犯罪阵营所作的举报会被丢弃；菜单会列出游戏中没有辖区的犯罪阵营。
- **`forget`**：与某个条目匹配的案件在 `afterDays` 天后被遗忘，只在 `while` 成立时计算天数；辖区得知又一起同类罪行时，天数重新计算。不与任何条目匹配的案件永远不会被遗忘。玩家在辖地之外时，`away()`
  成立；辖地是指定了该阵营的地点，或 `territory` 列出的地点，以及这些地点之内的地点。荒野大多不属于任何地点，因此算作在辖地之外。
- **`share`**：辖区在 `afterDays` 天后、且 `when` 成立时，把条目匹配的案件告知其他辖区。其他辖区按自己的法条判断这些案件。只有接到该案件举报的辖区才会共享它。

### 法条

```jsonc
{ "jurisdictions": { "skyrim:whiterun": { "statutes": { "realism:theft": {
    "title": "$Realism_Theft",
    "match": { "crimes": ["skyrim:theft"] },
    "when": "=incident.unitValue > 0",
    "punishments": {
      "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=floor(incident.count * incident.unitValue * 0.5)" } },
      "goods": { "punishment": "skyrim:confiscation" },
      // 30 天内已有三起偷窃被判决时，判处监禁。
      "cell":  { "punishment": "skyrim:jail", "when": "=record.charges('realism:theft', 30) >= 3", "params": { "days": 2 } }
    } } } } } }
```

辖区的每条法条，只要其 `match`、`when` 和 `conditions` 对某个案件都成立，就产生一项指控，即使它的刑罚一项都不适用。`match` 指定罪行、标签或两者；不填时，法条匹配所有案件。

法条的 ID 指所有辖区中以该 ID 设立的法条：上例的 `record.charges('realism:theft', 30)` 统计在任何领地被判决的偷窃，与 `realism:theft` 匹配的修正会改变每个领地的这类指控。以同样方式指控某种罪行的辖区各自设有同样的法条；以不同方式指控的辖区，例如罚金更高的白漫，则以同一 ID 设有自己的版本。

### 执法

```jsonc
{ "jurisdictions": { "skyrim:whiterun": { "enforcement": {
    "kill": {
      "order": 10,
      "match": { "crimes": ["skyrim:murder"] },
      "who": { "faction": "CrimeFactionWhiterun", "conditions": ["Self IsGuard NONE == 1", "Self GetDetected PlayerRef == 1"] },
      "encounter": "guards:attack" },
    "hunt": {
      "order": 20,
      "match": { "crimes": ["skyrim:murder"] },
      "when": "=charge.days >= 7",
      "who": { "faction": "0x805~CnPExampleHunters.esp" },
      "encounter": "ambush:roadside",
      "params": { "gang": "=clamp(1, charges('skyrim:murder'), 5)" } },
    "arrest": {
      "order": 30,
      "when": "=days_since('guards:arrest') >= 1 or charge.days < 1 / 24",
      "who": { "faction": "CrimeFactionWhiterun", "conditions": ["Self IsGuard NONE == 1"] },
      "encounter": "guards:arrest" } } } } }
```

- **规则在以下情况下适用**：所属辖区的某项指控或待执行的刑罚与它匹配（`match`：指控按 `crimes`、`tags`、`statutes` 或 `punishments` 匹配，待执行的刑罚按
  `due` 匹配），且它的 `when` 对该项成立。
- **`who`** 由阵营、关键字和条件组成，NPC 须符合给出的所有项。检查条件时以该 NPC 为主体、玩家为目标：看见玩家、与玩家的距离都是条件。
- **CnP 如何选择**：执法不在等待时，CnP 按 `order` 从小到大遍历所有辖区中适用的规则，选取第一条有可用 NPC 的规则。可用的 NPC 须已加载、活着、与 `who`
  匹配、不在战斗中、不在场景中，且不是玩家的追随者。CnP 以离玩家最近的可用 NPC 开始该规则的遭遇。上例中，被卫兵看见的杀人犯会遭到攻击，因为 `kill` 排在
  `arrest` 之前。
- **重试也是条件**：`days_since` 读取遭遇上次结束或回应上次被选择的时间，`charge.days` 读取指控的案件被举报以来的天数。上例的 `arrest` 每天开始一次逮捕，有新的举报时则立即开始。

### 遭遇

```jsonc
{ "encounters": {
    "guards:arrest": { "responses": {
      "guards:resist": {},
      "guards:bribe":  { "when": "=charges('skyrim:murder') == 0", "params": { "price": "=300 * incidents('')" } },
      "guards:persuade": { "when": "=offender.av('Speechcraft') >= 50" } } } } }
```

法律中该遭遇的条目没有列出的回应不能使用；`{}` 表示始终可用。遭遇的模组读取参数时，参数按当时生效的法律计算。

### 修正与刑罚

```jsonc
{ "modifiers": { "vanilla:guild_influence": {
    "label": "$Vanilla_Guild",
    "when": "=jurisdiction.is('skyrim:whiterun') and global('TGCrimeWhiterunTaken') == 1",
    "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } },
                 "keep":  { "remove": { "punishment": "skyrim:confiscation" } } } } },

  "punishments": {
    "skyrim:confiscation": { "order": 10 },
    // 缴纳罚金，或入狱服刑代替缴纳。
    "skyrim:fine": { "order": 20, "merge": { "gold": "sum" },
      "conversions": { "serve": { "label": "$Vanilla_Serve", "to": "skyrim:jail",
        "params": { "days": "=clamp(1, trunc(from.gold / 100), 7)", "skillLoss": "=trunc(from.gold / 10)" } } } },
    // 入狱服刑，或每天付 200 金币减少天数，谋杀除外。
    "skyrim:jail": { "order": 30, "merge": { "days": "sum", "skillLoss": "sum" },
      "conversions": { "buy_off": { "label": "$Realism_BuyOff", "to": "skyrim:fine", "partial": "days",
        "when": "=charges('skyrim:murder') == 0", "params": { "gold": "=from.days * 200" } } } } } }
```

- **修正的效果**是按比例调整、添加或移除一种刑罚。带 `match` 的修正在合并之前改变它匹配的指控；不带 `match` 的修正改变合并后的刑罚。由宣判选择应用哪些可用的修正。
- **合并**：各项指控的刑罚按刑罚种类合并。`merge` 说明每个参数如何合并：`sum`、`max`，或由 `total` 和 `next` 组成的表达式。没有设置 `merge`
  的参数：数字取最大值，布尔值有一个为 true 即为 `true`，文本或 Form 取第一个。
- **仍待执行的刑罚**在修正之后原样加入判决。
- **折算**把一种刑罚，或其中 `partial` 指定的部分，变为另一种刑罚；折算得到的刑罚不能再次折算。刑罚按 `order` 从小到大依次执行。

### 更改法律

菜单、导入和模组以同样的方式更改法律。更改以 JSON Pointer 指定法律的某一部分，例如 `/jurisdictions/skyrim:whiterun/statutes/realism:murder`。只有更改后的法律符合
Schema、其中指定的一切都存在、表达式都能编译时，更改才会生效；否则更改会被拒绝，法律保持原样。

| 法律更改时 | |
| --- | --- |
| 未结案件 | 重新计算其指控，无论罪行发生在何时 |
| 辖区已知的内容 | 遗忘和共享按新的法律进行；已遗忘的仍保持遗忘 |
| 执法 | 重新应用规则 |
| 进行中的遭遇 | 重新计算可以使用的回应；没有可判决的内容时取消遭遇 |
| 羁押 | 没有可判决的内容时结束 |
| 尚未接受的判决 | 失效：宣判重新询问 |
| 待执行的刑罚、犯罪记录 | 保持不变 |

## 表达式

以 `=` 开头的文本是 [ExprTk](https://www.partow.net/programming/exprtk/) 表达式，不含循环、赋值或变量，因此一定会结束，也不改变任何东西。可以使用
`if(condition, a, b)`，文本用单引号括起来：`charges('skyrim:murder')`。法律中的每一处只能读取该处已有的值：法条、`forget` 和 `share` 产生指控，所以不能读取指控。

| 名称 | 给出 |
| --- | --- |
| `incident.<field>`, `incident.days`, `incident.days_known`, `incident.id`, `incident.is(name)` | 法条、`forget` 或 `share` 所针对的案件；`days` 为自举报以来的天数，`days_known` 为自辖区得知它以来的天数 |
| `charge.<field>`, `charge.days`, `charge.days_known` | 执法规则检查的指控，或带 `match` 的修正所改变的指控；对于待执行的刑罚，天数从它变为待执行时算起 |
| `roll(key, min, max)` | 用于法条、`forget` 和 `share`：从 `min` 到 `max` 的整数，同一案件、同一 `key` 总是得到同一个数 |
| `offender`, `victim`, `enforcer`: `.av(name)`, `.gold`, `.level` | 玩家、受害者、执法者：角色数值，例如 `.av('Health')`；携带的金币；等级 |
| 同上：`.in_faction(form)`, `.has_perk(form)`, `.has_keyword(form)`, `.item_count(form)`, `.worn(form)` | 1 或 0，`item_count` 给出数量；Form 列表中任一 Form 匹配即算匹配 |
| `jurisdiction.is(id)`, `away()` | 辖区；玩家是否在其辖地之外 |
| `incidents(name, days, from)` | 辖区已知的某罪行、标签或法条的未结案件数，`''` 表示全部；给出 `days` 时只计 `days` 天内举报的案件，`from` 为 `'known'` 时改计这些天内得知的案件 |
| `charges(name)` | 辖区对某罪行、标签或法条的指控数，`''` 表示全部 |
| `record.charges(name, days, from)`, `record.charges_here(name, days, from)` | 整个犯罪记录中已判决的指控数，或其中由本辖区判决的指控数；给出 `days` 时只计 `days` 天内判决的指控，`from` 为 `'report'` 时改按举报时间计 |
| `days_since(id)` | 本辖区中某遭遇上次结束、或某回应上次被选择至今的游戏天数，从未发生时为一个极大的数；玩家被该辖区羁押时，回应记录会清空 |
| `sentence.value(punishment, param)`, `sentence.has(punishment)` | 正在计算的判决 |
| `params.<name>`, `from.<name>` | 刑罚的参数；正在折算的部分 |
| `total`, `next` | 用于 `merge`：目前已合并的值，以及下一个值 |
| `global(form)`, `today()` | 全局变量的值；当前日期，以游戏天数计 |
| `<namespace>.<name>(...)` | C++ 模组注册的函数 |

- **取值**：`is`、`has`、`in_faction`、`worn` 和 `away` 给出 1 或 0；天数都是游戏天数，所以一小时是 `1 / 24`。
- **名称**：不带冒号的名称是标签；带冒号的名称，若已安装以它为 ID 的罪行，就是该罪行，否则是法条。

## 处理者

CnP 向处理者任务上的脚本发送事件：

| 由谁指定 | 事件 | 脚本随后 |
| --- | --- | --- |
| 遭遇 | `OnCnPEncounter(string asEncounter)`：遭遇开始，执法者别名已填入 | 通过别名让执法者前来；提供投降和可以使用的回应；调用 `ChooseResponse` 并执行所选回应；调用 `SubmitTo` 或 `CancelEncounter` |
| | `OnCnPEncounterEnded(string asEncounter)`：遭遇已结束，无论以何种方式结束，别名已清空 | 停止 |
| 宣判 | `OnCnPCustody(Faction akJurisdiction, Actor akEnforcer)`：玩家已被羁押；宣判有别名时，别名中是玩家向其投降的 NPC | 看管玩家；查询修正、判决和折算；宣判；调用 `AcceptSentence`，玩家逃脱时调用 `EndCustody` |
| | `OnCnPCustodyEnded(Faction akJurisdiction)`：羁押已结束，无论以何种方式结束 | 停止宣判 |
| 刑罚 | `OnCnPPunishment(string asPunishment)`：现在执行该刑罚 | 执行刑罚，然后调用 `PunishmentDone` |
| | `OnCnPPunishmentEnded(string asPunishment)`：刑罚已结束：已完成、失败或被清除 | 停止 |

## 事件

脚本用 SKSE 的 `RegisterForModEvent` 监听；发送者是辖区的阵营。每个事件还会作为 Script Event 发送给 Story Manager，并带上 `CrimeAndPunishment.esm`
中的同名关键字，因此任务可以由它启动。C++ 用 `Listen` 监听。

| 事件 | 文本参数 | 数值参数 |
| --- | --- | --- |
| `CnP_IncidentRecorded` | 罪行 | 案件 |
| `CnP_EnforcementChanged` | — | — |
| `CnP_EncounterBegan` | 遭遇 | — |
| `CnP_EncounterEnded` | 遭遇 | 玩家投降时为 1，遭遇被取消时为 0 |
| `CnP_ResponseChosen` | 回应 | — |
| `CnP_SentenceAccepted` | — | — |
| `CnP_PunishmentEnded` | 刑罚 | 完成时为 1，失败时为 0，被清除时为 -1 |
| `CnP_SentenceDone` | `done`；有刑罚失败时为 `failed` | — |
| `CnP_LawChanged` | 更改的路径，整部法律为 `""`；没有发送者 | — |

`CnP_EnforcementChanged` 没有发送者，在适用的规则变化时发送，也在执法开始或停止等待时发送。

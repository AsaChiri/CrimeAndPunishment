# 模组作者指南

罪与罚（CnP）记录每一项罪行，得出指控和判决，并按照玩家的法律中的规则，决定每项内容何时被使用。内容来自模组：罪行及其举报、来找玩家的 NPC 以及他们到来后发生的事、刑罚，以及玩家如何被羁押和量刑。原版游戏的内容也是这样做出来的：CnP 入门包只使用本指南介绍的 API。

数据格式、表达式和事件见[参考](reference.md)；函数见 [`CnP.psc`](../../../CrimeAndPunishment/papyrus/CnP.psc) 和 [`CnP/API.h`](../../../CrimeAndPunishment/include/CnP/API.h)。

## CnP 如何运作

```mermaid
flowchart LR
    R[你的模组或 Vanilla Reports<br/>举报罪行] --> I[某个辖区<br/>知晓的案件]
    I --> C[按法条<br/>得出的指控]
    C --> E[执法规则：<br/>哪些 NPC，哪种遭遇]
    E --> N[遭遇：<br/>NPC 前来，提供回应]
    N -->|已取消| E
    N -->|玩家投降| S[由宣判负责的<br/>羁押与量刑]
    S --> P[刑罚]
```

1. **罪行被举报**给一个**辖区**，成为一个**案件**。辖区是法律为一个犯罪阵营（例如某个领地）定下的规则。
2. 辖区的**法条**把每个案件转为带有刑罚的**指控**。
3. **执法规则**规定在什么情况下由哪些 NPC 发起哪种**遭遇**。CnP 选出一个已加载的 NPC，把它填入遭遇的别名。
4. 遭遇所属的模组让该 NPC 前来，并提供遭遇的**回应**。玩家向某个 NPC **投降**，或者模组取消遭遇时，遭遇结束。
5. 玩家投降后即被**羁押**：辖区的**宣判**展示**判决**，应用修正和折算，并让判决得到接受。
6. CnP 依次通知每项**刑罚**的处理者执行该刑罚。

| 谁 | 决定什么 |
| --- | --- |
| CnP | 其间的一切：案件、指控、适用哪条规则、选哪个 NPC、哪些回应可以使用、判决、刑罚的顺序 |
| 玩家的法律 | 哪些罪行受到什么指控、谁在何时前来、哪些回应可以使用、各项数值 |
| 你的模组 | 你的内容是什么、做什么：罪行何时发生、NPC 说什么、回应做什么、刑罚如何执行 |

只有玩家的法律指定了你的内容，它才会被使用。每个存档的法律起初都是空的，由玩家导入一部法律，例如 *Vanilla*。所以请随模组附带一个指定你的内容的法律文件，供玩家导入，或者由你的模组合并到法律中，做法见下文。

每个部分把自己这部分发生的事告诉 CnP，之后的事由 CnP 执行：遭遇所属的模组告知玩家已投降（`SubmitTo`）或遭遇已取消（`CancelEncounter`），宣判告知判决已接受（`AcceptSentence`）或羁押已结束（`EndCustody`），刑罚的处理者告知刑罚已完成（`PunishmentDone`）。

引擎的犯罪函数不驱动 CnP。设置悬赏金、支付悬赏金和 `SendPlayerToJail` 在 CnP 中不起作用；清除某个阵营的悬赏金会使其辖区赦免玩家的罪行。举报罪行、赦免和让玩家投降，请使用 API。

## 用什么实现

| 我想要…… | 使用 |
| --- | --- |
| 添加一种罪行 | 一个定义，以及从 Papyrus 或 C++ 发出的举报 |
| 自己决定引擎的罪行是否被举报、何时被举报，例如依据目击者 | 为它们定义我自己的罪行，从 C++ 举报，并用法律关闭 Vanilla Reports 的罪行 |
| 让 NPC 找上玩家 | 一条指定这些 NPC 的执法规则。如果是我自己的 NPC，在 `IsEnforcerWanted` 为 true 期间由我把他们带到玩家附近 |
| 添加他们到来时发生的事：一段对话、一个场景、一次伏击 | 遭遇：一个定义，以及一个带有一个执法者别名的任务 |
| 添加一种刑罚 | 一个定义，以及一个作为其处理者的任务 |
| 负责羁押并宣布判决 | 宣判：一个定义和一个任务；如果要用到该 NPC，任务还要有一个执法者别名 |
| 让玩家设定我的内容所用的数值，例如贿赂的价钱 | 定义中的参数，由法律设定 |
| 决定何时使用我的内容 | 由玩家导入的法律文件，或由我的模组合并到法律中的法律文件 |
| 随游戏世界的变化调整，例如战争 | 变化发生时更改法律，之后恢复玩家原来的设置；或者设置一个由法律读取的全局变量 |
| 让 NPC 击败玩家，或让玩家自首 | 对该 NPC 调用 `SubmitTo` |
| 对玩家的罪行作出反应而不找上玩家，例如商店 | `GetCharges` 或 `GetIncidents` |
| 为法律提供一项计算 | C++ 表达式函数 |
| 在某件事发生时作出反应 | SKSE 模组事件、Story Manager 事件或 C++ 监听器 |
| 让玩家调整我的模组 | 我自己的菜单 |

## 你的模组文件

```text
Data/
├── MyMod.esp                                         任务、NPC、对话
├── Scripts/, Source/Scripts/                         编译时需要 CnP.psc，CnP 会把它安装到 Source/Scripts
└── SKSE/Plugins/CrimeAndPunishment/
    ├── Definitions/MyMod/*.json                      你的罪行、遭遇、刑罚、宣判
    └── Laws/MyMod.json                               你的法律文件
```

ID 请使用你自己的命名空间，例如 `mymod:smuggling`。C++ 模组复制 [`CnP/API.h`](../../../CrimeAndPunishment/include/CnP/API.h) 来使用，它采用 MIT 许可证；[示例模组](#示例模组)也是，它们的文件可以原样取用。

## 罪行

定义罪行，并写明举报所带的字段：

```jsonc
// Definitions/Talos/crimes.json
{ "crimes": {
    "talos:worship": { "title": "$Talos_Worship", "tags": ["heresy"], "fields": { "shrine": "form" } } } }
```

罪行发生时，向得知它的犯罪阵营举报。不带字段的举报只需调用一次 `CnP.Report`：

```papyrus
int incident = CnP.BeginReport("talos:worship", None, ThalmorFaction)
CnP.SetFieldForm(incident, "shrine", akShrine)
CnP.SendReport(incident)
```

如果罪行未登记，或者法律中没有该犯罪阵营的辖区，`BeginReport` 返回 0。所以还要随模组附带一个法律文件，为辖区写上指控该罪行的法条和派人前来的规则，需要时还要添加辖区。下例中，梭默审判者借用 Vanilla Scenes 中卫兵的对话进行逮捕；法条的 ID 不能与罪行的 ID 相同：

```jsonc
// Laws/Talos.json。EditorID（例如 ThalmorFaction）需要 powerofthree's Tweaks；0x123~Plugin.esp 无需它也能用。
{ "jurisdictions": { "talos:thalmor": { "faction": "ThalmorFaction", "presenter": "guards:conversation",
    "statutes": { "talos:heresy": { "title": "$Talos_Heresy", "match": { "crimes": ["talos:worship"] },
                                    "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 500 } } } } },
    "enforcement": {
      "justiciars": { "order": 10, "who": { "faction": "ThalmorFaction" }, "encounter": "guards:arrest" } } } } }
```

等玩家有了法律后只添加一次辖区，让玩家移除的内容保持移除：

```papyrus
bool added

Event OnInit()
    Register()
EndEvent

Function Register()        ; 玩家别名的 OnPlayerLoadGame 也会调用它：每次读档后，模组事件的注册都会失效
    if !added
        RegisterForModEvent("CnP_LawChanged", "OnLawChanged")
        AddJurisdiction()
    endif
EndFunction

Event OnLawChanged(string asEvent, string asPath, float afArg, Form akSender)
    AddJurisdiction()
EndEvent

Function AddJurisdiction()
    if CnP.ListLaw().Length == 0                      ; 玩家还没有设置法律
        return
    endif
    if CnP.GetLaw("/jurisdictions/talos:thalmor") == ""
        string error = CnP.ImportLaw("Talos", true)    ; 合并到法律中
        if error != ""
            Debug.Trace("Talos: " + error)             ; 下次法律更改时再试
            return
        endif
    endif
    added = true
    UnregisterForModEvent("CnP_LawChanged")
EndFunction
```

## 找上玩家的 NPC

任何 NPC 都可以成为执法者：执法规则的 `who` 按阵营、关键字和条件指定他们。CnP 从已加载的 NPC 中选择，所以带有自己 NPC 的模组要在规则需要时把他们带来，就像 [`example-hunters`](../../../mods/ExampleHunters) 那样：

```papyrus
Event OnInit()
    RegisterForModEvent("CnP_EnforcementChanged", "OnEnforcementChanged")   ; 在玩家别名的 OnPlayerLoadGame 中也要再注册一次
EndEvent

Event OnEnforcementChanged(string asEvent, string asArg, float afArg, Form akSender)
    Actor leader = Hunters[0].GetActorReference()   ; 由任务的别名创建，保持禁用
    if CnP.IsEnforcerWanted(leader)
        BringHuntersNearPlayer()
    elseif CnP.GetCustody() == "" && !IsHunter(CnP.GetEnforcer(CnP.GetRunningEncounter()))   ; 其中有人担任执法者时，以及羁押期间，留下他们
        SendHuntersHome()
    endif
EndEvent
```

他们发起哪种遭遇由规则指定：可以是卫兵的逮捕，也可以是其他模组的遭遇。

## 遭遇

遭遇是一个带有一个引用别名的任务，这个别名就是**执法者别名**。CnP 把它选中的 NPC 填入该别名，遭遇由此开始；遭遇结束时，CnP 清空该别名。执法者所做的一切都放在别名上：让执法者走到玩家面前并打招呼的 AI 包、以别名为条件（`GetIsAliasRef`）的对话，以及脚本。请给任务设置较高的优先级，让它的 AI 包胜过其他任务的。

定义中写明任务、别名、时限和回应（见[参考](reference.md#定义)）。任务的脚本如下，取自 [`example-ambush`](../../../mods/ExampleAmbush)：

```papyrus
Event OnCnPEncounter(string asEncounter)
    string[] usable = CnP.GetResponses(asEncounter)
    CnPExampleAmbushFight.SetValue((usable && usable.Find("ambush:fight") >= 0) as int)   ; 战斗台词的条件
    CnPExampleAmbushRun.SetValue((usable && usable.Find("ambush:run") >= 0) as int)
    BringGang(CnP.GetParamFloat(asEncounter, "gang") as int)   ; 人数由法律中的规则设定
EndEvent

Function Surrender()       ; 始终提供
    CnP.SubmitTo(Ambusher.GetActorReference())
EndFunction

Function Fight()
    if CnP.ChooseResponse("ambush:roadside", "ambush:fight")
        StartFight()   ; 打倒伏击者时调用 CnP.CancelEncounter，战败时调用 CnP.SubmitTo
    endif
EndFunction
```

法律决定你的哪些回应可以使用，投降则始终提供。回应有三种结局：玩家向某个 NPC 投降（`SubmitTo`）；遭遇被取消，指控保留（`CancelEncounter`）；或者什么都没有了结，玩家重新选择，这时不调用任何函数。时限已到或没有可判决的内容时，CnP 会自行取消遭遇；执法者死亡时怎么办，由你的模组决定。

回应之后发生什么由法律决定。CnP 记录玩家选择的每个回应，执法规则可以读取这些记录，例如 `days_since('guards:resist') < 2 / 24`。

## 刑罚

刑罚的处理者是一个任务：CnP 通知时，任务的脚本执行刑罚，然后报告执行结果：

```papyrus
Event OnCnPPunishment(string asPunishment)
    Work(CnP.GetParamFloat(asPunishment, "days"), CnP.GetJurisdiction(asPunishment))
    CnP.PunishmentDone(asPunishment, true)      ; 失败时为 false：该刑罚及其后的刑罚仍待执行
EndEvent
```

刑罚从量刑结束时玩家所在的地方开始。`OnCnPPunishmentEnded` 通知脚本停止，有模组清除该刑罚时也会通知。

## 宣判

宣判掌管羁押：从玩家投降到判决被接受，玩家看到的一切都由它负责，可以就地进行，也可以在别处进行。每个辖区指定一个宣判。如果定义声明了别名，CnP 会把玩家投降的那个 NPC 放进这个别名。以 [`example-magistrate`](../../../mods/ExampleMagistrate) 为例，它的法警把玩家带到法庭：

```papyrus
Event OnCnPCustody(Faction akJurisdiction, Actor akEnforcer)
    jurisdiction = akJurisdiction
    Courtroom.ForceRefTo(CnP.GetParamForm("magistrate:court", "courtroom") as ObjectReference)   ; 法警的 AI 包走向的地方
    GotoState("Escort")
    RegisterForSingleUpdate(1.0)
EndEvent

State Escort
    Event OnUpdate()
        if PlayerGotAway()
            CnP.SendReport(CnP.BeginReport("magistrate:flight", None, jurisdiction))   ; 它自己的罪行，规则可以匹配
            CnP.EndCustody("magistrate:court")
        elseif AtCourt()
            Present()
        else
            RegisterForSingleUpdate(1.0)
        endif
    EndEvent
EndState

Function Present()
    sentence = CnP.GetSentence()
    served = CnP.Convert(sentence, "skyrim:fine", ConversionToJail(sentence))   ; 法律中没有这种折算时为 0
    merciful = CnP.ApplyModifier(sentence, "magistrate:mercy")                  ; 该修正不可用时为 0
    ShowAnswers()
EndFunction

Function Accept(int aiWay)
    if !CnP.AcceptSentence(SentenceOf(aiWay))   ; 已过时：重新获取
        Present()
        CnP.AcceptSentence(SentenceOf(aiWay))
    endif
EndFunction
```

法律中可用的任何修正，宣判都可以凭其显示名提供；任何折算也是如此。

## 战败

无论战斗因何而起，也无论有没有遭遇，战败的玩家都可以向胜者投降。如果该 NPC 的辖区没有可判决的内容，`SubmitTo` 返回 false：

```papyrus
Function PlayerDefeatedBy(Actor akWinner)
    if !CnP.SubmitTo(akWinner)
        HandleDefeatMyself(akWinner)
    endif
EndFunction
```

## 更改玩家的法律

法律属于玩家，所以更改法律的模组要：

- 读取玩家的设置，只更改它需要的部分；
- 只添加一次自己的内容，让玩家移除的内容保持移除；
- 只有在玩家之后没有改动过某项内容时，才把它改回去。

[`example-war`](../../../mods/ExampleWar) 在围城期间把白漫的偷窃罚金提高到三倍。它把白漫偷窃的法条复制为罚金更高的 `war:theft`，用它替换偷窃的法条，围城结束后再换回偷窃的法条，除非玩家此间已移除 `war:theft` 或换回了偷窃的法条：

```papyrus
string Property Statutes = "/jurisdictions/skyrim:whiterun/statutes/" AutoReadOnly
string Property Tripled = "{ \"punishments\": { \"fine\": { \"params\": { \"gold\": \"=max(1, floor(incident.count * incident.unitValue * 1.5))\" } } } }" AutoReadOnly
string before   ; 围城期间，白漫偷窃的法条，以 JSON 表示

Function SiegeBegins()
    string theft = CnP.GetLaw(Statutes + "vanilla:theft")
    if theft == "" || CnP.GetLaw(Statutes + "war:theft") != ""
        return
    endif
    CnP.SetLaw(Statutes + "war:theft", theft)
    CnP.PatchLaw(Statutes + "war:theft", Tripled)
    CnP.SetLaw(Statutes + "vanilla:theft", "null")
    before = theft
EndFunction

Function SiegeEnds()
    if CnP.GetLaw(Statutes + "war:theft") != "" && CnP.GetLaw(Statutes + "vanilla:theft") == ""
        CnP.SetLaw(Statutes + "vanilla:theft", before)
        CnP.SetLaw(Statutes + "war:theft", "null")
    endif
    before = ""
EndFunction
```

模组也可以只添加一次法律中的某个部分，让它读取模组插件的某个全局变量，此后只需设置该变量：`"when": "=global('0x802~MyMod.esp') == 1"`。

## C++

SKSE 插件拥有 Papyrus API 的每个调用，此外还能注册表达式函数、监听事件。以 [`example-cpp`](../../../mods/ExampleCpp) 为例：

```cpp
// 在 kPostLoad 或之后调用。未安装 CnP 时为 nullptr。
api = CnP::API::Request();
api->RegisterFunction("necromancy.skill", &skill);  // 在它的法律文件中："gold": "=100 + 4 * necromancy.skill(incident.effect)"
api->Listen(&sentenceAccepted, CnP::API::MaskOf(CnP::API::EventType::kSentenceAccepted));

// 玩家的复活法术作用于某个领地的死亡 NPC 时。
const CnP::API::Field fields[]{ { .name = "effect", .number = static_cast<double>(effect->GetFormID()), .text = nullptr } };
api->Report({ .crime = "necromancy:raising", .victim = dead->GetFormID(), .jurisdiction = hold->GetFormID(), .fields = fields, .fieldCount = 1 });
```

函数和监听器在主线程上调用。表达式函数执行要快，并且不改变任何东西。

## 翻译

用英语编写模组的文本，各语言的文本则按游戏的格式存放。有游戏语言的文本时，CnP 和游戏显示该语言的文本，没有时显示英语。

- **定义和法律文件**：标题、显示名或说明写成 `$KEY`，例如 `"title": "$MyMod_Smuggling"`。CnP 在 `Interface/Translations/<name>_<LANGUAGE>.txt` 中查找它，其中 `<name>` 是你的定义文件夹名 `MyMod`，或你的法律文件名，`<LANGUAGE>` 是游戏的语言，例如 `ENGLISH` 或 `CHINESE`。翻译文件采用带 BOM 的 UTF-16 LE 编码，每行一条文本：键、制表符、文本。
- **你的插件**：将它标记为本地化，并为每条文本提供各种语言的版本。游戏读取 `Strings/MyMod_<Language>.STRINGS` 以及该语言的另外两个字符串文件，某种语言没有这些文件时什么也不显示，所以要附带每种语言的字符串文件，没有译文的就从英语复制。
- **翻译别人的模组**：制作一个模组，放入你的语言的翻译文件和字符串文件，文件名与原模组相同，安装在原模组之后。它不改动原模组的任何文件。

## 示例模组

每个示例都是 [`mods`](../../../mods) 中一个独立的模组，都在游戏中测试过。示例模组的下载包可以安装其中任意几个，并附带源代码。

| 示例 | 演示内容 | 使用 |
| --- | --- | --- |
| [`example-vigilants`](../../../mods/ExampleVigilants) | 只有一个法律文件：斯坦德尔的警戒者针对带有 `heresy` 标签的罪行发起卫兵的逮捕 | JSON |
| [`example-hunters`](../../../mods/ExampleHunters) | 自己的 NPC，在执法规则需要时被带来 | Papyrus、插件 |
| [`example-ambush`](../../../mods/ExampleAmbush) | 带有自己回应的遭遇，以羁押或取消告终，以及一个让它与 `example-hunters` 搭配的法律文件 | JSON、Papyrus、插件 |
| [`example-war`](../../../mods/ExampleWar) | 在围城期间更改玩家的法律，之后再恢复 | Papyrus、插件 |
| [`example-magistrate`](../../../mods/ExampleMagistrate) | 羁押是押送上法庭，可以逃脱；量刑是一场法庭场景 | JSON、Papyrus、插件 |
| [`example-cpp`](../../../mods/ExampleCpp) | 由 DLL 举报的罪行、表达式函数、监听器 | JSON、C++ |

## 测试你的模组

- **CnP 的菜单**：*已安装*页面显示你的定义，以及法律中用到它们的部分；*状态*页面显示 CnP 掌握的情况；*调试*页面可以举报、赦免和投降。
- **控制台命令** `cnp`，需要 ConsoleUtil Extended：`cnp report <crime>` 针对所选引用举报，`cnp charges <jurisdiction>` 查看指控，`cnp submit` 向所选 NPC 投降。单独输入 `cnp` 会列出所有命令。
- **日志**：SKSE 日志文件夹中的 `CrimeAndPunishment.log`，记录定义文件中的错误、被拒绝的法律更改，以及 CnP 忽略的每次引擎犯罪函数调用和发起调用的脚本。
- **影子模式**：在 `SKSE/Plugins/CrimeAndPunishment.ini` 的 `[Diagnostics]` 下设置 `bShadowMode = true` 后，引擎的犯罪系统像原版游戏中一样运行，CnP 则记录案件、得出指控，但不采取行动。
- **游戏内自动化测试**：CnP 自己的测试运行在 [Skyrim Test Framework](../../../extern/SkyrimTestFramework) 上，它从 SKSE 插件中运行 Catch2 测试。

## 常见问题

| 现象 | 原因与解决办法 |
| --- | --- |
| 举报返回 0 | 罪行未登记（没有定义，或被法律关闭），或者法律中没有该犯罪阵营的辖区 |
| 举报之后什么也没发生 | 辖区没有与之匹配的法条，或者没有适用的执法规则。玩家的法律必须指定你的内容 |
| “罪与罚在读档时停止运行” | 某个定义文件不符合其 Schema，或指定了不存在的内容；或者法律指定了未安装的内容。日志和菜单会列出每个错误 |
| 你的任务收不到事件 | 处理者任务没有运行，或者定义指定的是另一个 Form。别名按名称查找，不区分大小写 |
| 执法者不来 | 另一个优先级更高的任务把该 NPC 放在带有 AI 包的别名中。请给你的任务设置较高的优先级。CnP 不会选择正在战斗或正处于场景中的 NPC |
| 读档后收不到模组事件 | 每次读档后注册都会失效：在玩家别名的 `OnPlayerLoadGame` 中重新注册 |
| 任务的对话没有加载 | 随游戏启动且带有对话主题的任务需要其插件的 SEQ 文件，该文件由 Creation Kit 生成 |
| 台词的条件读到旧值 | CnP 的事件可能在台词开始后才到达脚本。在台词的脚本片段中再向 CnP 查询一次 |
| `AcceptSentence` 返回 false | 判决已过时：得出它的依据发生了变化。重新获取判决 |
| 判决 ID 失效 | 判决 ID 只在下次读档之前有效 |
| `int` 或 `bool` 参数读出 0 | 用 `GetParamFloat` 读取 |
| 法律的更改被拒绝 | 错误信息会说明原因。更改后的法律仍须符合 Schema、只指定存在的内容，并且能够编译；法律在别处指定的法条，不能从设有它的最后一个辖区中移除 |
| 所有调用都返回 0、`""` 或 `None` | CnP 在读档时停止运行 |

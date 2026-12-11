# 罪与罚

[English](README.md) · 简体中文

罪与罚（CnP）是一个 SKSE 插件，用来取代天际自带的犯罪系统。

在原版游戏中，犯下的罪行只会累加到领地的悬赏金上，领地记住的也只有这笔悬赏金。罪与罚则会记下每一项罪行：犯了什么罪、在哪里、针对谁；如果是偷窃，还有偷了什么、值多少钱。之后会发生什么，由随每个存档保存的一套规则决定，罪与罚把它称为法律。法律规定哪些罪行会受到指控、判处什么刑罚，谁会来找玩家、什么时候来，玩家可以对他们说什么，以及最终的判决。

罪与罚附带的法律玩起来和原版游戏一样：卫兵走到你面前，你可以交罚金、去坐牢、拒捕，或者试着贿赂、说服他们。这套法律的每个部分都可以在游戏内的菜单中修改，其他模组也可以加入自己的罪行、人物和场景。

罪与罚目前是 Alpha 版，已在天际 1.7.104、1.6.1170、1.6.640 和 1.5.97 上进行过游戏内测试，不支持天际 VR。如果遇到问题，请[提交 issue](https://github.com/AsaChiri/CrimeAndPunishment/issues)。

## 可以更改什么

下面是菜单中可以做到的几个例子：

- 让偷窃的代价等于赃物的价值，并把屡教不改的小偷送进监狱；
- 让领地在你离开一周后淡忘小偷小摸，并把谋杀告知它的盟友；
- 选择每个领地由谁来找你，以及他们是立即前来，还是只为重罪而来；
- 决定卫兵是否收受贿赂、贿赂要花多少钱，以及什么时候能说服他们；
- 允许用坐牢的天数抵罚金，或者用金币抵掉坐牢的天数。

法律随存档保存。你可以把它导出为文件分享给别人，也可以导入别人的法律。

## 附带的内容

罪与罚本身只提供这套系统。原版游戏的罪行、场景和规则在同一个下载包里的“CnP 入门包”中，分为三个独立的模组：Vanilla Reports 像原版游戏那样发现并举报罪行，Vanilla Scenes 带来卫兵、战友团和赏金猎人，Vanilla Law 则是法律文件 *Vanilla*，在菜单中导入它，就能像原版游戏那样游玩。

入门包只使用罪与罚的公开 API。任何模组都可以用同一套 API 添加罪行并举报它们，在有人来找玩家时带来自己的人物和场景，添加刑罚，或者改变羁押和宣判玩家的方式。这套 API 是稳定的，今后的版本只会在其上增加内容。具体用法见[模组作者指南](docs/zh-CN/guide/modding.md)。

## 文档

- [玩家指南](docs/zh-CN/guide/players.md)介绍如何安装罪与罚、如何游玩，以及如何在菜单中更改法律。
- [模组作者指南](docs/zh-CN/guide/modding.md)说明罪与罚的运作方式，以及如何在它的基础上开发；[参考](docs/zh-CN/guide/reference.md)列出数据格式、表达式和事件。
- [参与贡献](CONTRIBUTING.md)说明如何构建和测试罪与罚。[设计文档](docs/design/01-concepts.md)介绍它的概念与架构、它如何接管引擎的犯罪系统、它的数据和 API、路线图，以及与其他模组的兼容性。
- 设计背后的研究包括[原版犯罪系统](docs/research/vanilla-crime-system.md)、[模组生态](docs/research/ecosystem.md)和[工具链](docs/research/toolchain.md)。

## 运行要求

天际特别版或周年纪念版 1.7.104、1.6.1170、1.6.640 或 1.5.97，以及 [SKSE64](https://skse.silverlock.org/)、[Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) 和
[SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352)。详见[玩家指南](docs/zh-CN/guide/players.md#安装)。罪与罚和入门包提供英文和简体中文版本。

## 许可证

[GPL-3.0-or-later](LICENSE)。API（[`CnP/API.h`](CrimeAndPunishment/include/CnP/API.h) 和 [`CnP.psc`](CrimeAndPunishment/papyrus/CnP.psc)）以及[示例模组](docs/zh-CN/guide/modding.md#示例模组)采用 [MIT](LICENSE-MIT) 许可证，模组可以直接使用。

## 致谢

罪与罚建立在 [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG)、[SKSE Menu Framework](https://github.com/QTR-Modding/SKSE-Menu-Framework-3-API)、[ConsoleUtil Extended](https://github.com/KrisV-777/ConsoleUtil-Extended)、[Dynamic String Distributor](https://github.com/SkyHorizon3/SSE-Dynamic-String-Distributor) 的条件解析器、[CLibUtil](https://github.com/powerof3/CLibUtil)、[MergeMapper](https://github.com/alandtse/MergeMapper)、[ExprTk](https://www.partow.net/programming/exprtk/)、[Spriggit](https://github.com/Mutagen-Modding/Spriggit) 和 [Mutagen](https://github.com/Mutagen-Modding/Mutagen) 之上，也得益于天际模组社区的研究成果。

# Player guide

Crime and Punishment (CnP) replaces Skyrim's crime system. In the original game, a crime only adds to a bounty. With CnP, the hold a crime is
reported to remembers it: what you did, and for a theft, what you took and what it was worth. A set of rules that you control, which CnP calls the
law, decides what each crime costs, who comes for you, what you can say to them, and what your sentence is.

CnP comes with a law called *Vanilla*. With it, the game plays as it always has: guards come for you, and you pay, go to jail or resist. From there,
you can change whatever you like in CnP's menu, while you play.

## What you can change

Each crime is charged by the statutes of the hold that knows of it, and the sentence adds up the punishments of every charge: a fine, jail,
confiscation of stolen goods, or a punishment that another mod adds. You decide what each crime costs, and whether a sentence can be lightened, for
example by the Thieves Guild's influence, or served another way, such as a fine served as days in jail.

You also decide who comes for you and when. It can be the guards, or with other mods, other people, such as bounty hunters; they can come at
once, after a week, only for murder, or only when they see you. When they come, the law decides what you can say: whether a guard takes a bribe,
what it costs, and when persuasion works.

Holds can forget petty theft after you have stayed away for a week, and allied holds can tell each other about a murder.

The law is saved with your game. You can export it to a file, share it, or import someone else's.

## Installing

| | |
| --- | --- |
| Game | Skyrim Special Edition or Anniversary Edition, 1.7.104, 1.6.1170, 1.6.640 or 1.5.97; Skyrim VR isn't supported |
| Required | [SKSE64](https://skse.silverlock.org/), [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444), [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) |
| Recommended | [ConsoleUtil Extended](https://www.nexusmods.com/skyrimspecialedition/mods/133569), for the console command `cnp`; [powerofthree's Tweaks](https://www.nexusmods.com/skyrimspecialedition/mods/51073), to name forms by editor ID in law files |
| Optional | [MergeMapper](https://www.nexusmods.com/skyrimspecialedition/mods/74689), if you merge plugins that a law file names |

Use the versions of these mods made for your game's version.

Install CnP's download with your mod manager. Its installer installs Crime and Punishment and offers the three parts of the CnP Starter Pack,
which brings the original game's crimes, scenes and law to CnP: Vanilla Reports reports your crimes as the game does, Vanilla Scenes brings the
guards, the Companions and the bounty collector, and Vanilla Law is the *Vanilla* law file. All three are chosen; leave one out only for a mod
that takes its place.

The load order of CnP's plugins doesn't matter.

## Languages

CnP and the Starter Pack are in English and Simplified Chinese, and follow the game's language: Chinese when the game is set to Chinese. For Chinese
in CnP's menu, set `EnableChinese = true` under `[Fonts]` in SKSE Menu Framework's `SKSE/Plugins/SKSEMenuFramework.ini`.

A translation into another language is a mod of its own, installed after the mods it translates. Where it has no text, English shows.

## Getting started

1. Load a save, or start a new game. CnP is best added when you have no bounty and aren't in jail: bounties from before aren't carried over.
2. Open SKSE Menu Framework (**F1** by default) and choose **Crime and Punishment**.
3. The **Law** page says *The law is empty.* Choose **Vanilla**, and **Import**.

Until you import a law, nothing you do is charged.

## Playing with the Vanilla law

When someone sees you commit a crime, it is reported to the hold. As in the original game, the guards then come for you: a guard who reaches you,
or who sees you while you're wanted for something serious, walks up and speaks to you.

You can come quietly, and then pay your fine, or serve it in jail if the hold has one. You can resist, and the guards attack. You can also offer a
bribe if you are in the Thieves Guild or have the Bribery perk, try to persuade the guard if your Speech is 75 or more, or use your influence as
the hold's Thane. If you started the conversation yourself over something minor, you can say never mind.

To yield during a fight, put your weapon away and wait two seconds. The guards stop, and you are in their custody.

In jail, sleep in your cell to serve your time. Breaking out is a new crime, and whatever you didn't serve is still due.

The Companions ask you to pay for anything you took in Jorrvaskr. The bounty collector finds you in the wilderness when a hold wants you for a
murder, or for many crimes; paying the collector clears you with that hold.

The game's own bounty display only shows whether you are wanted, as a small number. What you are charged with is on CnP's Status page.

## CnP's menu

Open SKSE Menu Framework, then **Crime and Punishment**:

| Page | Shows |
| --- | --- |
| **Installed** | what your mods add: crimes, encounters, presenters and punishments. Each shows which parts of the law use it. A crime's checkbox turns it on or off. |
| **Law** | your law, a tab for each part. This is where you change it. |
| **Import and export** | loads a law file into your law, or saves your law as a file. |
| **Status** | who is coming for you, whether you're in custody, and each hold's open crimes and charges. |
| **Debug** | runs CnP's commands, such as reporting a crime or pardoning, to try things out. |

**Changing a value:** open an entry with its arrow, click a value, type, and press Enter or click elsewhere. If CnP accepts it, a green line says
*Done*; if not, a red line says why, and nothing changed. Hover over **(?)** to see what a part means.

- **Add...** adds a part to an entry, and **New...** at the bottom adds an entry.
- **x** removes a part or an entry; removing an entry asks first.
- A value that starts with `=` is a calculation, such as `=floor(incident.count * incident.unitValue * 0.5)`.
- An empty value removes that part.

## Changing the law

The law has four parts, one tab each on the Law page:

| Tab | Decides |
| --- | --- |
| **Jurisdictions** | each hold: what a crime costs there, as statutes that match crimes and give punishments; who comes for you, and when; how it sentences you, what it forgets and whom it tells |
| **Encounters** | what you can say when they come, and what it costs |
| **Modifiers** | what can lighten a sentence, such as the Thieves Guild's influence |
| **Punishments** | their order, how they add up, and what they can be turned into, such as a fine into jail |

A few changes to the Vanilla law, to try:

- **Make theft in Whiterun cost the full value:** *Jurisdictions* → `skyrim:whiterun` → `statutes` → `vanilla:theft` → `punishments` → `fine` →
  `params` → `gold`: change `0.5` to `1`. Each hold has its own theft statute.
- **Stop counting trespassing:** on the *Installed* page, *Crimes*, uncheck `skyrim:trespass`.
- **Make bribes cheaper:** *Encounters* → `guards:arrest` → `guards:bribe` → `params` → `price`: change `100` to `50`.
- **Let anyone bribe a guard:** in the same response, remove `when`. Only its condition stays: not while you trespass.
- **Make Whiterun forget petty crimes:** *Jurisdictions* → `skyrim:whiterun` → **Add...** → `forget`, then a new entry in it with `match` →
  `tags`: `property`, and `afterDays`: `7`. Add `while`: `=away()` to count only the days you stay out of the hold.
- **Serve fewer days in jail:** *Punishments* → `skyrim:fine` → `conversions` → `serve` → `params` → `days`: change `100` to `200`, a day per
  200 gold.

Law files from other mods are on the **Import and export** page. Check **Merge into the law** to add one to your law; without it, the file replaces
your law. To keep your law, or share it, type a name under **Export**: the file is saved in `Data/SKSE/Plugins/CrimeAndPunishment/Laws`, or in your
mod manager's overwrite folder.

The [reference](reference.md#the-law) describes every part of the law and every name a calculation can use.

## Removing CnP or a mod

To remove a mod that your law uses, first take its content out of the law, pardon its crimes and clear its punishments on the *Debug* page, let
anything of it that is running end, and save. Then uninstall it.

If you remove CnP, the game gets back the bounties it had before you installed CnP. Uninstall CnP and the Starter Pack, then type
`startquest DialogueCrimeGuards` and `startquest DLC2DialogueCrimeGuards` in the console to bring back the original arrest dialogue.

## The console command

With ConsoleUtil Extended, `cnp` in the console reports, pardons and shows what a hold knows, as the *Debug* page does. `cnp` alone lists its
commands. A hold is named by its crime faction's form ID, such as `0x267ea` for Whiterun.

## When something goes wrong

- **"CnP stopped at load":** something your law or your save uses is missing, usually a mod that was uninstalled or changed. The message and the menu
  list what is missing. Put the mod back and load again. Until then, CnP does nothing, and when you save, it keeps its data as it was.
- **Nobody comes for you:** check that your law isn't empty, and look at the *Status* page for the hold's charges.
- **Other crime mods:** a mod that changes bounties by script does nothing with CnP. A mod that takes over paying fines, such as No Crime
  Teleport RE or PlayerPayCrimeGold Tweak, is incompatible. Lines that other mods add to the original arrest dialogue don't appear. More in
  [Compatibility](../design/07-compatibility.md).
- **Reporting a problem:** open an issue on GitHub, with `CrimeAndPunishment.log` from `Documents/My Games/Skyrim Special Edition/SKSE`.

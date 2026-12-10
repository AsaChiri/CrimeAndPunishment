// SPDX-License-Identifier: GPL-3.0-or-later
// Player-visible text and its languages. The text is English in the code and data; each language's is in translation files,
// `<name>_<LANGUAGE>.txt` in a mod's Interface/Translations, in the game's format, and in the plugins' text. Every language CnP ships translates
// every key and every plugin text of every mod, and the documents for players and mod authors.
import { existsSync, readFileSync, readdirSync } from "node:fs";
import path from "node:path";
import { parse } from "yaml";

const root = path.resolve(process.argv[2] ?? ".");
const read = (file) => readFileSync(path.join(root, file), "utf8");
const list = (folder) => (existsSync(path.join(root, folder)) ? readdirSync(path.join(root, folder), { withFileTypes: true }) : []);

// The languages CnP ships besides English: the game's name for each, and its code, which names its documents.
const languages = new Map([["CHINESE", "zh-CN"]]);
// Spriggit's name for each language of a plugin's text.
const pluginLanguage = (language) => language[0] + language.slice(1).toLowerCase();

const failures = [];
const fail = (where, what) => failures.push(`${where}: ${what}`);

// ---- Translation files ----

// The keys and texts of a translation file, in UTF-16 LE with a BOM; a line each.
function readTranslations(file) {
	const bytes = readFileSync(path.join(root, file));
	const texts = new Map();
	if (bytes[0] !== 0xff || bytes[1] !== 0xfe) {
		fail(file, "doesn't begin with the BOM of UTF-16 LE, which the game reads");
		return texts;
	}
	for (const [index, line] of bytes.subarray(2).toString("utf16le").split("\n").entries()) {
		const text = line.replace(/\r$/, "");
		const match = text.match(/^(\$[^\t]+)\t(.+)$/);
		if (!text) {
			continue;
		} else if (!match) {
			fail(`${file}:${index + 1}`, "isn't a line of $KEY, a tab, and its text");
		} else if (/\u00a7|docs\/[\w-]+\/[\w.-]+\.md/.test(match[2])) {
			fail(`${file}:${index + 1}`, `${match[1]} points to a document; text the player sees says what it needs itself`);
		} else if (texts.has(match[1])) {
			fail(`${file}:${index + 1}`, `${match[1]} is in the file twice`);
		} else {
			texts.set(match[1], match[2]);
		}
	}
	return texts;
}

// Each mod's folder (CnP's own is CrimeAndPunishment) with its translation files: by name, by language.
const mods = ["CrimeAndPunishment", ...list("mods").filter((entry) => entry.isDirectory()).map((entry) => `mods/${entry.name}`)];
const translations = new Map();
for (const mod of mods) {
	const folder = `${mod}/Interface/Translations`;
	const byName = new Map();
	for (const entry of list(folder).filter((entry) => entry.isFile())) {
		const match = entry.name.match(/^(.+)_([A-Z]+)\.txt$/);
		if (!match) {
			fail(`${folder}/${entry.name}`, "a translation file is named <name>_<LANGUAGE>.txt, in capitals as the game's sLanguage");
			continue;
		}
		const [, name, language] = match;
		if (language !== "ENGLISH" && !languages.has(language)) {
			fail(`${folder}/${entry.name}`, `${language} isn't a language CnP ships: ${[...languages.keys()].join(", ")}`);
		}
		byName.set(name, byName.get(name) ?? new Map());
		byName.get(name).set(language, { file: `${folder}/${entry.name}`, texts: readTranslations(`${folder}/${entry.name}`) });
	}
	translations.set(mod, byName);
}

// {} and {N} in a text, in order.
const placeholders = (text) => [...text.matchAll(/\{\d*\}/g)].map(([found]) => found).sort();

for (const [mod, byName] of translations) {
	for (const [name, byLanguage] of byName) {
		const english = byLanguage.get("ENGLISH");
		if (!english) {
			fail(`${mod}/Interface/Translations`, `${name} has no ENGLISH file, which every language falls back to`);
			continue;
		}
		for (const language of languages.keys()) {
			const translated = byLanguage.get(language);
			if (!translated) {
				fail(english.file, `has no ${language} file`);
				continue;
			}
			for (const [key, text] of english.texts) {
				if (!translated.texts.has(key)) {
					fail(translated.file, `${key} isn't translated`);
				} else if (placeholders(text).join() !== placeholders(translated.texts.get(key)).join()) {
					fail(translated.file, `${key} has ${placeholders(translated.texts.get(key)).join(" ") || "no placeholders"}; English has ${placeholders(text).join(" ") || "none"}`);
				}
			}
			for (const key of translated.texts.keys()) {
				if (!english.texts.has(key)) {
					fail(translated.file, `${key} isn't in the ENGLISH file`);
				}
			}
		}
	}
}

// ---- Where keys are used ----

// The English texts of a mod's translation files, by key.
const englishOf = (mod) => new Map([...(translations.get(mod) ?? new Map()).values()].flatMap((byLanguage) => [...(byLanguage.get("ENGLISH")?.texts ?? [])]));
const used = new Map(mods.map((mod) => [mod, new Set()]));

// CnP's code names its keys; its schema's descriptions and its console command's help have keys of their own, whose English is their text.
const cnp = englishOf("CrimeAndPunishment");
const sources = (folder) =>
	list(folder).flatMap((entry) => (entry.isDirectory() ? sources(`${folder}/${entry.name}`) : /\.(cpp|h)$/.test(entry.name) ? [`${folder}/${entry.name}`] : []));
for (const file of sources("CrimeAndPunishment/src")) {
	for (const [, key] of read(file).matchAll(/"(\$CnP_\w+)"/g)) {
		if (key.endsWith("_")) {
			continue;  // the start of a key the code completes
		}
		used.get("CrimeAndPunishment").add(key);
		if (!cnp.has(key)) {
			fail(file, `${key} isn't in CrimeAndPunishment_ENGLISH.txt`);
		}
	}
}
const derived = new Map();
const pointerToken = (key) => String(key).replaceAll("~", "~0").replaceAll("/", "~1");
const walk = (node, pointer) => {
	if (Array.isArray(node)) {
		node.forEach((value, index) => walk(value, `${pointer}/${index}`));
	} else if (node && typeof node === "object") {
		if (typeof node.description === "string") {
			derived.set(`$CnP_law#${pointer}`, { text: node.description, source: "law.schema.json" });
		}
		Object.entries(node).forEach(([key, value]) => walk(value, `${pointer}/${pointerToken(key)}`));
	}
};
walk(JSON.parse(read("CrimeAndPunishment/schemas/law.schema.json")), "");
for (const sub of parse(read("CrimeAndPunishment/SKSE/CustomConsole/CrimeAndPunishment.yaml")).subs ?? []) {
	derived.set(`$CnP_Command_${sub.name}`, { text: sub.help, source: "the console command's file" });
	for (const arg of (sub.args ?? []).filter((arg) => arg.help)) {
		derived.set(`$CnP_Command_${sub.name}_${arg.name}`, { text: arg.help, source: "the console command's file" });
	}
}
for (const [key, { text, source }] of derived) {
	used.get("CrimeAndPunishment").add(key);
	if (cnp.get(key) !== text) {
		fail("CrimeAndPunishment_ENGLISH.txt", `${key} is ${cnp.has(key) ? `"${cnp.get(key)}"` : "missing"}; ${source} has "${text}"`);
	}
}

// A mod's definitions and law files: their titles, labels and descriptions are $KEYs of its own translation files. CnP reads a mod's translation
// files by the names of its folders of definitions and of its law files.
const jsonFiles = (folder) =>
	list(folder).flatMap((entry) => (entry.isDirectory() ? jsonFiles(`${folder}/${entry.name}`) : entry.name.endsWith(".json") ? [`${folder}/${entry.name}`] : []));
for (const mod of mods) {
	const data = mod === "CrimeAndPunishment" ? "CrimeAndPunishment/src/core/data" : `${mod}/SKSE/Plugins/CrimeAndPunishment`;
	const english = englishOf(mod);
	for (const file of jsonFiles(data)) {
		for (const [, field, text] of read(file).matchAll(/"(title|label|description)"\s*:\s*"((?:[^"\\]|\\.)*)"/g)) {
			if (!text.startsWith("$")) {
				fail(file, `the ${field} "${text}" is player-visible text: a $KEY of the mod's translation files`);
				continue;
			}
			used.get(mod).add(text);
			if (!english.has(text)) {
				fail(file, `${text} isn't in an ENGLISH translation file of ${mod}`);
			}
		}
	}
	const names = new Set([
		...(mod === "CrimeAndPunishment" ? ["CrimeAndPunishment"] : []),
		...list(`${data}/Definitions`).filter((entry) => entry.isDirectory()).map((entry) => entry.name),
		...list(`${data}/Laws`).filter((entry) => entry.name.endsWith(".json")).map((entry) => entry.name.slice(0, -5)),
	]);
	for (const [name, byLanguage] of translations.get(mod)) {
		if (!names.has(name)) {
			fail(byLanguage.values().next().value.file, `CnP doesn't read it: its name is the mod's ${[...names].join(", ") || "none"}`);
		}
	}
	for (const key of english.keys()) {
		if (!used.get(mod).has(key)) {
			fail(`${mod}/Interface/Translations`, `${key} isn't used`);
		}
	}
}

// ---- Plugins ----

// A plugin's text, in Spriggit's form: a localized plugin's has a string per language, English's in ASCII, as the build copies it to every
// language without a translation.
const yamlFiles = (folder) =>
	list(folder).flatMap((entry) => (entry.isDirectory() ? yamlFiles(`${folder}/${entry.name}`) : entry.name.endsWith(".yaml") ? [`${folder}/${entry.name}`] : []));
for (const mod of mods) {
	const plugin = `${mod}/plugin`;
	const texts = [];
	const walkText = (node, file) => {
		if (Array.isArray(node)) {
			node.forEach((value) => walkText(value, file));
		} else if (node && typeof node === "object") {
			if ("TargetLanguage" in node) {
				texts.push({ file, node });
			}
			Object.values(node).forEach((value) => walkText(value, file));
		}
	};
	yamlFiles(plugin).forEach((file) => walkText(parse(read(file)), file));
	if (!texts.length) {
		continue;
	}
	if (!(parse(read(`${plugin}/RecordData.yaml`)).ModHeader?.Flags ?? []).includes("Localized")) {
		fail(`${plugin}/RecordData.yaml`, "the plugin has text, and isn't localized");
	}
	for (const { file, node } of texts) {
		const strings = new Map((node.Values ?? [{ Language: node.TargetLanguage, String: node.Value }]).map((value) => [value.Language, String(value.String ?? "")]));
		const english = strings.get("English");
		if (english === undefined) {
			fail(file, "a text has no English");
			continue;
		}
		if (/[^\x00-\x7f]/.test(english)) {
			fail(file, `"${english}" isn't ASCII`);
		}
		for (const language of languages.keys()) {
			if (!strings.get(pluginLanguage(language))) {
				fail(file, `"${english}" has no ${pluginLanguage(language)}`);
			}
		}
	}
}

// ---- Documents ----

// The documents for players and mod authors, and the README, in each language: the same sections as English.
const headings = (file) => [...read(file).replace(/```[\s\S]*?```/g, "").matchAll(/^(#+) /gm)].map(([, level]) => level.length).join();
for (const code of languages.values()) {
	const pairs = [
		["README.md", `README.${code}.md`],
		...list("docs/guide").filter((entry) => entry.name.endsWith(".md")).map((entry) => [`docs/guide/${entry.name}`, `docs/${code}/guide/${entry.name}`]),
	];
	for (const [english, translated] of pairs) {
		if (!existsSync(path.join(root, translated))) {
			fail(english, `has no ${code} translation, ${translated}`);
		} else if (headings(english) !== headings(translated)) {
			fail(translated, `its headings, by level, aren't those of ${english}: ${headings(translated)} and ${headings(english)}`);
		}
	}
}

failures.forEach((failure) => console.error(failure));
process.exit(failures.length ? 1 : 0);

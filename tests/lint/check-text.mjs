// SPDX-License-Identifier: GPL-3.0-or-later
import { execFileSync } from "node:child_process";
import { readFileSync, readdirSync, statSync } from "node:fs";
import path from "node:path";

const root = path.resolve(process.argv[2] ?? ".");

const publicFiles = execFileSync("git", ["ls-files", "--cached", "--others", "--exclude-standard"], { cwd: root, encoding: "utf8" })
	.split("\n")
	.filter((file) => file && statSync(path.join(root, file), { throwIfNoEntry: false })?.isFile());

const textOf = new Map(
	publicFiles
		.map((file) => [file, readFileSync(path.join(root, file))])
		.filter(([, bytes]) => !bytes.subarray(0, 8000).includes(0))
		.map(([file, bytes]) => [file, bytes.toString("utf8")]),
);

function* proseLines(file) {
	let fenced = false;
	for (const [index, line] of textOf.get(file).split("\n").entries()) {
		if (file.endsWith(".md") && line.trimStart().startsWith("```")) {
			fenced = !fenced;
		} else if (!fenced || !file.endsWith(".md")) {
			yield [index + 1, line];
		}
	}
}

const sections = new Map(
	readdirSync(path.join(root, "docs/design"))
		.filter((name) => /^\d\d-.*\.md$/.test(name))
		.map((name) => [
			name.slice(0, 2),
			new Set([...readFileSync(path.join(root, "docs/design", name), "utf8").matchAll(/^#{2,} (\d+(?:\.\d+)*)\.? /gm)].map((match) => match[1])),
		]),
);

const isDoc = (file) => (file.startsWith("docs/") && file.endsWith(".md")) || /^README(\.[\w-]+)?\.md$/.test(file) || file === "CONTRIBUTING.md";
const isSource = (file) => /\.(cpp|h|psc)$/.test(file);
// A version of an original game's script is one of its fragment scripts, named for the form ID of the record it belongs to.
const isVersion = (file) => /^mods\/[^/]+\/Source\/Scripts\/[^/]+_[0-9A-F]{8}\.psc$/i.test(file);
const isTest = (file) => /^tests\/(?:unit|menu\/src|game\/src)\/[^/]+\.cpp$/.test(file);
const firstMatch = (pattern) => (line) => (line.match(pattern) ?? []).slice(0, 1);

const lineRules = [
	{
		rule: "documents describe the current design only, without history wording",
		applies: isDoc,
		check: firstMatch(/\b(earlier|previously|formerly|no longer|anymore|instead of)\b|不再|原先|曾经|取而代之|旧版/i),
	},
	{
		rule: "public files hold no machine paths",
		applies: () => true,
		check: firstMatch(/(?<![A-Za-z0-9])[A-Z]:[\\/]\w|\/(?:mnt\/)?[a-z]\/Users\/|[\\/](?:Users|home)[\\/][^\\/\s]+[\\/]|[A]ppData|steamapp[s]/),
	},
	{
		rule: "a section a document cites as '04 \u00a73' is a section of that design document",
		applies: isDoc,
		check: (line) =>
			[...line.matchAll(/\b(0\d) \u00a7(\d+(?:\.\d+)*)/g)]
				.filter(([, doc, section]) => !sections.get(doc)?.has(section))
				.map(([citation]) => citation),
	},
	{
		rule: "only documents point to documents: code, data and text say what they need themselves",
		applies: (file) => !isDoc(file),
		check: firstMatch(/\u00a7|docs\/[\w-]+\/[\w.-]+\.md/),
	},
];

const fileRules = [
	{
		rule: "a source file begins with its license: MIT for the SDK (CrimeAndPunishment/include/, CrimeAndPunishment/papyrus/) and the example mods (mods/Example*/), GPL-3.0-or-later for the rest",
		applies: (file) => isSource(file) && !isVersion(file),
		check: (file, text) => {
			const license = /^(CrimeAndPunishment\/(include|papyrus)|mods\/Example[^/]*)\//.test(file) ? "MIT" : "GPL-3.0-or-later";
			return text.split("\n", 1)[0].endsWith(`SPDX-License-Identifier: ${license}`) ? [] : [`not ${license}`];
		},
	},
	{
		rule: "a version of an original game's script (mods/*/Source/Scripts/) begins by saying so, and what it changes",
		applies: isVersion,
		check: (file, text) => (text.startsWith("; A version of the original game's script, which ") ? [] : ["no such first line"]),
	},
	{
		rule: "no STL type crosses the C++ API: its header uses only <cstddef> and <cstdint>",
		applies: (file) => file === "CrimeAndPunishment/include/CnP/API.h",
		check: (file, text) => [
			...text.matchAll(/#include\s*[<"](?!cstddef>|cstdint>)[^>"]*[>"]/g),
			...text.matchAll(/\bstd::(?!u?int\d+_t\b|size_t\b)\w+/g),
		].map(([found]) => found),
	},
];

// Tests are organized by feature: each file's test cases have one feature tag, the same for all of them (a hidden tag such as [.shadow] counts as
// shadow; tags beginning with ! are Catch2's), and a name says what the test shows.
function testFailures() {
	const failures = [];
	for (const [file, text] of [...textOf].filter(([name]) => isTest(name))) {
		const features = new Set();
		for (const [, literals, tags = ""] of text.matchAll(/^TEST_CASE\(((?:\s*"(?:[^"\\]|\\.)*")+)\s*(?:,\s*"([^"]*)")?\s*\)/gm)) {
			const name = [...literals.matchAll(/"((?:[^"\\]|\\.)*)"/g)].map((match) => match[1]).join("");
			const feature = [...tags.matchAll(/\[([^\]]*)\]/g)].map((match) => match[1].replace(/^\./, "")).filter((tag) => tag && !tag.startsWith("!"));
			if (/^[A-Z]+-\d+/.test(name)) {
				failures.push(`${file}: "${name}" begins with an ID; a test's name says what it shows`);
			}
			if (feature.length !== 1) {
				failures.push(`${file}: "${name}" has ${feature.length} feature tags; a test has its file's one`);
			}
			feature.forEach((tag) => features.add(tag));
		}
		if (features.size > 1) {
			failures.push(`${file}: its tests have the feature tags ${[...features].join(", ")}; a file holds the tests of one feature`);
		}
	}
	return failures;
}

const failures = testFailures();
for (const [file, text] of textOf) {
	for (const { rule, check } of lineRules.filter((rule) => rule.applies(file))) {
		for (const [number, line] of proseLines(file)) {
			check(line).forEach((what) => failures.push(`${file}:${number}: ${what} (${rule})`));
		}
	}
	for (const { rule, check } of fileRules.filter((rule) => rule.applies(file))) {
		check(file, text).forEach((what) => failures.push(`${file}: ${what} (${rule})`));
	}
}

failures.forEach((failure) => console.error(failure));
process.exit(failures.length ? 1 : 0);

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

const isDoc = (file) => (file.startsWith("docs/") && file.endsWith(".md")) || file === "README.md";
const isSource = (file) => /\.(cpp|h|psc)$/.test(file);
const isCoreTest = (file) => /^tests\/unit\/[^/]+\.cpp$/.test(file);
const firstMatch = (pattern) => (line) => (line.match(pattern) ?? []).slice(0, 1);

const lineRules = [
	{
		rule: "documents describe the current design only, without history wording",
		applies: isDoc,
		check: firstMatch(/\b(earlier|previously|formerly|no longer|anymore|instead of)\b/i),
	},
	{
		rule: "public files hold no machine paths",
		applies: () => true,
		check: firstMatch(/(?<![A-Za-z0-9])[A-Z]:[\\/]\w|\/(?:mnt\/)?[a-z]\/Users\/|[\\/](?:Users|home)[\\/][^\\/\s]+[\\/]|[A]ppData|steamapp[s]/),
	},
	{
		rule: "a section cited as '04 §3.3' is a section of that design document",
		applies: () => true,
		check: (line) =>
			[...line.matchAll(/\b(0\d) §(\d+(?:\.\d+)*)/g)]
				.filter(([, doc, section]) => !sections.get(doc)?.has(section))
				.map(([citation]) => citation),
	},
];

const fileRules = [
	{
		rule: "a source file begins with its license: MIT for the SDK (CrimeAndPunishment/include/, CrimeAndPunishment/papyrus/), GPL-3.0-or-later for the rest",
		applies: isSource,
		check: (file, text) => {
			const license = /^CrimeAndPunishment\/(include|papyrus)\//.test(file) ? "MIT" : "GPL-3.0-or-later";
			return text.split("\n", 1)[0].endsWith(`SPDX-License-Identifier: ${license}`) ? [] : [`not ${license}`];
		},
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

function testIdFailures() {
	const names = [...textOf]
		.filter(([file]) => isCoreTest(file))
		.flatMap(([, text]) => [...text.matchAll(/^TEST_CASE\("([^"]*)/gm)].map((match) => match[1]));
	const ids = names.map((name) => name.match(/^([A-Z]+-\d+[a-z]?): /)?.[1]);
	return [
		...names.filter((name, index) => !ids[index]).map((name) => `tests: no ID in "${name}"`),
		...ids.filter((id, index) => id && ids.indexOf(id) !== index).map((id) => `tests: ${id} names two tests`),
	];
}

const failures = testIdFailures();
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

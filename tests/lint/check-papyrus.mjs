// SPDX-License-Identifier: GPL-3.0-or-later
// CnP's Papyrus API declares as native exactly the functions that the DLL registers for it, by name, which Papyrus matches without case; and
// the C++ API has each of them, as a function of IAPI1 of the same name.
import { readFileSync } from "node:fs";
import path from "node:path";

const root = path.resolve(process.argv[2] ?? ".");
const api = "CrimeAndPunishment/papyrus/CnP.psc";
const bridge = "CrimeAndPunishment/src/bridge/Papyrus.cpp";
const header = "CrimeAndPunishment/include/CnP/API.h";
const read = (file) => readFileSync(path.join(root, file), "utf8");
const byName = (names) => new Map(names.map((name) => [name.toLowerCase(), name]));

// The report built in steps, which C++ Report takes in one call.
const papyrusOnly = new Set(["BeginReport", "SetFieldForm", "SetFieldInt", "SetFieldFloat", "SetFieldString", "SendReport"]);

const declared = byName([...read(api).matchAll(/^[^;\n]*\bFunction\s+(\w+)\s*\([^)\n]*\)[^;\n]*\bnative\b/gim)].map(([, name]) => name));
const registered = byName([...read(bridge).matchAll(/^\s*CNP_NATIVE\((\w+)\)/gm)].map(([, name]) => name));
const iapi = read(header).match(/\bclass IAPI1\b[\s\S]*?\n\t\};/)?.[0] ?? "";
const cpp = new Set([...iapi.matchAll(/\bvirtual\s[^;(]*?\b(\w+)\s*\(/g)].map(([, name]) => name));

const failures = [
	...[...declared].filter(([key]) => !registered.has(key)).map(([, name]) => `${api}: ${name} is native, and ${bridge} doesn't register it`),
	...[...registered].filter(([key]) => !declared.has(key)).map(([, name]) => `${bridge}: registers ${name}, which ${api} doesn't declare native`),
	...[...declared.values()]
		.filter((name) => !papyrusOnly.has(name) && !cpp.has(name))
		.map((name) => `${api}: ${name} is native, and IAPI1 in ${header} has no function ${name}`),
];
if (declared.size === 0) {
	failures.push(`${api}: no native function found`);
}
if (cpp.size === 0) {
	failures.push(`${header}: no function of IAPI1 found`);
}
for (const failure of failures) {
	console.error(failure);
}
process.exitCode = failures.length ? 1 : 0;

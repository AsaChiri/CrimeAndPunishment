// SPDX-License-Identifier: GPL-3.0-or-later
// The console command's file (docs/design/02 §11) names global functions of CnP's Papyrus API, and gives each its parameters in order, as
// ConsoleUtil Extended passes them.
import { readFileSync } from "node:fs";
import path from "node:path";
import { parse } from "yaml";

const root = path.resolve(process.argv[2] ?? ".");
const file = "CrimeAndPunishment/SKSE/CustomConsole/CrimeAndPunishment.yaml";
const command = parse(readFileSync(path.join(root, file), "utf8"));
const api = readFileSync(path.join(root, "CrimeAndPunishment/papyrus/CnP.psc"), "utf8");

// CnP.psc's global functions by name, with their parameters' types.
const functions = new Map();
for (const [, name, params] of api.matchAll(/^(?:\w+(?:\[\])?\s+)?Function\s+(\w+)\(([^)]*)\)\s+global\s+native/gim)) {
	const types = params.trim() ? params.split(",").map((param) => param.trim().split(/\s+/)[0].toLowerCase()) : [];
	functions.set(name.toLowerCase(), types);
}

const failures = [];
if (command.script !== "CnP") {
	failures.push(`its script is ${command.script}: CnP's Papyrus API is CnP`);
}
for (const sub of command.subs ?? []) {
	const params = functions.get(String(sub.func).toLowerCase());
	const args = (sub.args ?? []).map((arg) => String(arg.type).toLowerCase());
	if (!params) {
		failures.push(`${sub.name}: CnP.psc has no global function ${sub.func}`);
	} else if (args.join(", ") !== params.join(", ")) {
		failures.push(`${sub.name}: its args are (${args.join(", ")}), and ${sub.func} takes (${params.join(", ")})`);
	}
}

for (const failure of failures) {
	console.error(`${file}: ${failure}`);
}
process.exitCode = failures.length ? 1 : 0;

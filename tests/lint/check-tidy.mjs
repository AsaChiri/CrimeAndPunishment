// SPDX-License-Identifier: GPL-3.0-or-later
import { execFile } from "node:child_process";
import { readFileSync } from "node:fs";
import { availableParallelism } from "node:os";
import path from "node:path";
import { promisify } from "node:util";

const [clangTidy, buildDir, sourceDir] = process.argv.slice(2);

const files = JSON.parse(readFileSync(path.join(buildDir, "compile_commands.json"), "utf8"))
	.map((command) => path.resolve(command.directory, command.file))
	.filter((file) => /^(CrimeAndPunishment\/src\/(core|ui)|tests\/unit)\/[^/]+\.cpp$/.test(path.relative(sourceDir, file).replaceAll("\\", "/")));

const run = promisify(execFile);
let failed = files.length === 0;
async function worker() {
	for (let file = files.shift(); file; file = files.shift()) {
		try {
			await run(clangTidy, ["-p", buildDir, "--quiet", file], { maxBuffer: 64 * 1024 * 1024 });
		} catch (error) {
			failed = true;
			console.error(`${file}:\n${error.stdout}${error.stderr}`);
		}
	}
}
await Promise.all(Array.from({ length: availableParallelism() }, worker));
process.exit(failed ? 1 : 0);

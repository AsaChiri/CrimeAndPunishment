// SPDX-License-Identifier: GPL-3.0-or-later
// PexNames <pex>...: clears the names of the user and the machine that compiled each Papyrus script, which the compiler writes in its header,
// so that a script a download brings doesn't name them. The header is big-endian: the magic FA57C0DE, the version (2 bytes), the game (2), the
// compile time (8), then the source file's, the user's and the machine's names, each a 2-byte length and its bytes.
if (args.Length == 0) {
	Console.Error.WriteLine("usage: PexNames <pex>...");
	return 1;
}
foreach (var path in args) {
	var pex = File.ReadAllBytes(path);
	if (pex.Length < 22 || pex[0] != 0xFA || pex[1] != 0x57 || pex[2] != 0xC0 || pex[3] != 0xDE) {
		Console.Error.WriteLine($"{path}: not a compiled Skyrim script");
		return 1;
	}
	int Skip(int a_at) => a_at + 2 + (pex[a_at] << 8 | pex[a_at + 1]);
	var user = Skip(16);  // after the source file's name
	var end = Skip(Skip(user));
	if (end > pex.Length) {
		Console.Error.WriteLine($"{path}: its header is cut short");
		return 1;
	}
	if (end - user == 4) {
		continue;  // both names already empty
	}
	using var output = File.Create(path);
	output.Write(pex, 0, user);
	output.Write([0, 0, 0, 0]);
	output.Write(pex, end, pex.Length - end);
}
return 0;

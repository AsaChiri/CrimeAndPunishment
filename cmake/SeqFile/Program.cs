// SPDX-License-Identifier: GPL-3.0-or-later
// SeqFile <plugin> <seq>: writes the plugin's SEQ file, which the game reads from Data/SEQ/<plugin name>.seq to load the dialogue of the quests
// that start with the game. It lists those of the plugin's quests that have topics in it, as the Creation Kit does: their form IDs as the plugin
// numbers them, 4 bytes each, little-endian. A plugin without such quests has no SEQ file.
using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Skyrim;

if (args.Length != 2) {
	Console.Error.WriteLine("usage: SeqFile <plugin> <seq>");
	return 1;
}
var (pluginPath, seqPath) = (args[0], args[1]);

using var plugin = SkyrimMod.CreateFromBinaryOverlay(pluginPath, SkyrimRelease.SkyrimSE);
var masters = plugin.ModHeader.MasterReferences.Select(m => m.Master).ToList();
uint FormId(FormKey a_key) => (uint)(a_key.ModKey == plugin.ModKey ? masters.Count : masters.IndexOf(a_key.ModKey)) << 24 | a_key.ID;

var withTopics = plugin.DialogTopics.Select(t => t.Quest.FormKey).ToHashSet();
var quests = plugin.Quests.Where(q => q.Flags.HasFlag(Quest.Flag.StartGameEnabled) && withTopics.Contains(q.FormKey)).ToList();
if (quests.Count == 0) {
	if (File.Exists(seqPath)) {
		File.Delete(seqPath);
	}
	return 0;
}
Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(seqPath))!);
using var seq = new BinaryWriter(File.Create(seqPath));
foreach (var quest in quests) {
	seq.Write(FormId(quest.FormKey));
	Console.WriteLine($"{Path.GetFileName(seqPath)}: {quest.EditorID} {FormId(quest.FormKey):X8}");
}
return 0;

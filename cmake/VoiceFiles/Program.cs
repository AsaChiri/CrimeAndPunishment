// SPDX-License-Identifier: GPL-3.0-or-later
// VoiceFiles <plugin> <voices> <Data folder> <output folder>: copies the voice files of the lines that <voices>, a JSON object such as
// { "0x890~VanillaScenes.esp": "0xF8A7C~Skyrim.esm" }, gives the plugin's lines, from the archives of the game in <Data folder> into
// <output folder>/Sound/Voice/<plugin>/<voice type>/, named for the plugin's lines as the engine looks for them: the editor ID of the line's quest
// cut to 10 characters, that of its topic cut to 15, the line's form ID in the plugin and the response's number. A line can't share the lines of a
// quest that hasn't run, as the engine keeps none of them (docs/design/03 §5.2), so it says one with a copy of its voice.
using System.Text.Json;
using Mutagen.Bethesda;
using Mutagen.Bethesda.Archives;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Skyrim;

if (args.Length != 4) {
	Console.Error.WriteLine("usage: VoiceFiles <plugin> <voices> <Data folder> <output folder>");
	return 1;
}
var (pluginPath, voicesPath, dataPath, outputPath) = (args[0], args[1], args[2], args[3]);

using var plugin = SkyrimMod.CreateFromBinaryOverlay(pluginPath, SkyrimRelease.SkyrimSE);
var quests = plugin.Quests.ToDictionary(q => q.FormKey, q => q.EditorID ?? "");
var lines = new Dictionary<FormKey, (IDialogTopicGetter Topic, IDialogResponsesGetter Line)>();
foreach (var topic in plugin.DialogTopics) {
	foreach (var line in topic.Responses) {
		lines[line.FormKey] = (topic, line);
	}
}

var voiceFolder = Path.Combine(outputPath, "Sound", "Voice", plugin.ModKey.FileName);
if (Directory.Exists(voiceFolder)) {
	Directory.Delete(voiceFolder, true);
}

// The voice files in the archives of a plugin, <plugin>.bsa and <plugin> - Voices*.bsa, by "<line's form ID>_<response>".
var voices = new Dictionary<ModKey, ILookup<string, (string VoiceType, string Extension, IArchiveFile File)>>();
ILookup<string, (string VoiceType, string Extension, IArchiveFile File)> VoicesOf(ModKey a_mod)
{
	if (voices.TryGetValue(a_mod, out var found)) {
		return found;
	}
	var name = a_mod.Name.ToLowerInvariant();
	var prefix = $@"sound\voice\{a_mod.FileName.String.ToLowerInvariant()}\";
	var files = new List<(string Key, (string, string, IArchiveFile) Voice)>();
	foreach (var archive in Directory.EnumerateFiles(dataPath, "*.bsa")) {
		var archiveName = Path.GetFileNameWithoutExtension(archive).ToLowerInvariant();
		if (archiveName != name && !archiveName.StartsWith($"{name} - voices")) {
			continue;
		}
		foreach (var file in Archive.CreateReader(GameRelease.SkyrimSE, archive).Files) {
			var path = file.Path.ToLowerInvariant().Replace('/', '\\');
			var parts = path.Split('\\');
			if (!path.StartsWith(prefix) || parts.Length != 5) {
				continue;
			}
			var stem = Path.GetFileNameWithoutExtension(parts[4]).Split('_');
			if (stem.Length >= 3) {
				files.Add(($"{stem[^2]}_{stem[^1]}", (parts[3], Path.GetExtension(parts[4]), file)));
			}
		}
	}
	return voices[a_mod] = files.ToLookup(f => f.Key, f => f.Voice);
}

FormKey Key(string a_text)
{
	var parts = a_text.Split('~');
	return new FormKey(ModKey.FromFileName(parts[1]), Convert.ToUInt32(parts[0], 16));
}
string Cut(string a_text, int a_length) => a_text.Length <= a_length ? a_text : a_text[..a_length];

var errors = new List<string>();
using var map = JsonDocument.Parse(File.ReadAllText(voicesPath), new JsonDocumentOptions { CommentHandling = JsonCommentHandling.Skip, AllowTrailingCommas = true });
foreach (var entry in map.RootElement.EnumerateObject()) {
	var key = Key(entry.Name);
	var source = Key(entry.Value.GetString() ?? "");
	if (!lines.TryGetValue(key, out var found)) {
		errors.Add($"{entry.Name}: {plugin.ModKey} has no such line");
		continue;
	}
	var (topic, line) = found;
	if (string.IsNullOrEmpty(topic.EditorID) || !quests.TryGetValue(topic.Quest.FormKey, out var quest) || quest.Length == 0) {
		errors.Add($"{entry.Name}: the line's topic and its quest need editor IDs in {plugin.ModKey}");
		continue;
	}
	var name = $"{Cut(quest, 10)}_{Cut(topic.EditorID, 15)}_{key.ID:X8}";
	foreach (var response in line.Responses) {
		var files = VoicesOf(source.ModKey)[$"{source.ID:x8}_{response.ResponseNumber}"].ToList();
		if (files.Count == 0) {
			errors.Add($"{entry.Name}: {entry.Value} has no voice file for the response {response.ResponseNumber}");
		}
		foreach (var (voiceType, extension, file) in files) {
			var target = Path.Combine(voiceFolder, voiceType, $"{name}_{response.ResponseNumber}{extension}");
			Directory.CreateDirectory(Path.GetDirectoryName(target)!);
			File.WriteAllBytes(target, file.GetBytes());
			Console.WriteLine($"{plugin.ModKey}: {voiceType}\\{Path.GetFileName(target)}");
		}
	}
}
foreach (var error in errors) {
	Console.Error.WriteLine($"{Path.GetFileName(voicesPath)}: {error}");
}
return errors.Count == 0 ? 0 : 1;

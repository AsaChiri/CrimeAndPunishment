// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/Text.h"

#include <algorithm>
#include <cctype>
#include <cstdint>

namespace cnp::ui
{
	namespace
	{
		void AppendUtf8(std::string& a_out, char32_t a_code)
		{
			if (a_code < 0x80) {
				a_out += static_cast<char>(a_code);
			} else if (a_code < 0x800) {
				a_out += static_cast<char>(0xC0 | (a_code >> 6));
				a_out += static_cast<char>(0x80 | (a_code & 0x3F));
			} else if (a_code < 0x10000) {
				a_out += static_cast<char>(0xE0 | (a_code >> 12));
				a_out += static_cast<char>(0x80 | ((a_code >> 6) & 0x3F));
				a_out += static_cast<char>(0x80 | (a_code & 0x3F));
			} else {
				a_out += static_cast<char>(0xF0 | (a_code >> 18));
				a_out += static_cast<char>(0x80 | ((a_code >> 12) & 0x3F));
				a_out += static_cast<char>(0x80 | ((a_code >> 6) & 0x3F));
				a_out += static_cast<char>(0x80 | (a_code & 0x3F));
			}
		}

		// UTF-16 LE, after its BOM, as UTF-8; a lone surrogate becomes U+FFFD.
		std::string Utf8Of(std::string_view a_utf16)
		{
			std::string text;
			text.reserve(a_utf16.size());
			const auto unit = [&](std::size_t a_at) {
				return static_cast<char16_t>(static_cast<std::uint8_t>(a_utf16[a_at]) | (static_cast<std::uint8_t>(a_utf16[a_at + 1]) << 8));
			};
			for (std::size_t i = 0; i + 1 < a_utf16.size(); i += 2) {
				const char16_t first = unit(i);
				if (first >= 0xD800 && first < 0xDC00 && i + 3 < a_utf16.size()) {
					const char16_t second = unit(i + 2);
					if (second >= 0xDC00 && second < 0xE000) {
						AppendUtf8(text, 0x10000 + ((static_cast<char32_t>(first) - 0xD800) << 10) + (second - 0xDC00));
						i += 2;
						continue;
					}
				}
				AppendUtf8(text, first >= 0xD800 && first < 0xE000 ? U'�' : static_cast<char32_t>(first));
			}
			return text;
		}
	}

	bool Text::Add(std::string_view a_bytes)
	{
		if (!a_bytes.starts_with("\xFF\xFE")) {
			return false;
		}
		const auto text = Utf8Of(a_bytes.substr(2));
		std::size_t start = 0;
		while (start < text.size()) {
			auto end = text.find('\n', start);
			if (end == std::string::npos) {
				end = text.size();
			}
			auto line = std::string_view(text).substr(start, end - start);
			start = end + 1;
			if (line.ends_with('\r')) {
				line.remove_suffix(1);
			}
			const auto tab = line.find('\t');
			if (line.starts_with('$') && tab != std::string_view::npos && tab > 1) {
				_texts.insert_or_assign(std::string(line.substr(0, tab)), std::string(line.substr(tab + 1)));
			}
		}
		return true;
	}

	std::string Text::operator()(std::string_view a_text) const
	{
		if (a_text.starts_with('$')) {
			if (const auto found = _texts.find(std::string(a_text)); found != _texts.end()) {
				return found->second;
			}
		}
		return std::string(a_text);
	}

	std::string Fill(std::string_view a_text, const std::vector<std::string>& a_args)
	{
		std::string text;
		std::size_t next = 0;
		for (std::size_t i = 0; i < a_text.size(); ++i) {
			if (a_text[i] == '{') {
				const auto close = a_text.find('}', i);
				const auto inside = close == std::string_view::npos ? std::string_view() : a_text.substr(i + 1, close - i - 1);
				if (close != std::string_view::npos && inside.size() <= 2 && std::ranges::all_of(inside, [](unsigned char a_char) { return std::isdigit(a_char); })) {
					const std::size_t index = inside.empty() ? next++ : static_cast<std::size_t>(std::stoul(std::string(inside)));
					if (index < a_args.size()) {
						text += a_args[index];
						i = close;
						continue;
					}
				}
			}
			text += a_text[i];
		}
		return text;
	}
}

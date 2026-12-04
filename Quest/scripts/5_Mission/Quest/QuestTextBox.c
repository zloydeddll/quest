// A text field whose text never runs out of its box: the engine's edit box does not scroll its text, so
// its own text is hidden and the text is drawn over it, broken into lines that fit (the KPK does the same).
// While typing, the end of the text is shown; the mouse wheel over the field scrolls the lines.
class QuestTextBox
{
	Widget m_Root;
	EditBoxWidget m_Input;
	MultilineTextWidget m_View;
	int m_Scroll;
	string m_LastText = "#";
	string m_Shown = "#";
	int m_LineCount;
	int m_Visible = 1;

	void QuestTextBox(Widget root)
	{
		m_Root = root;
		if (!root)
			return;
		m_Input = EditBoxWidget.Cast(root.FindAnyWidget("Input"));
		m_View = MultilineTextWidget.Cast(root.FindAnyWidget("View"));
		if (m_Input)
			m_Input.SetColor(ARGB(0, 0, 0, 0));
	}

	bool Owns(Widget w)
	{
		return w && (w == m_Input || w == m_Root || w == m_View);
	}

	void Reset()
	{
		m_Scroll = 0;
		m_LastText = "#";
		m_Shown = "#";
	}

	void Scroll(int lines)
	{
		m_Scroll += lines;
		m_Shown = "#";
	}

	void Sync()
	{
		if (!m_Input || !m_View || !m_Root || !m_Root.IsVisible())
			return;
		string text = m_Input.GetText();
		string cleaned = DropTornTail(text);
		if (cleaned != text)
		{
			m_Input.SetText(cleaned);
			text = cleaned;
		}
		bool focused = GetFocus() == m_Input;

		float bw;
		float bh;
		m_Root.GetScreenSize(bw, bh);
		if (bw <= 4 || bh <= 4)
			return;
		int sw;
		int sh;
		GetScreenSize(sw, sh);
		if (sh <= 0)
			sh = 1080;
		int chars = bw * 0.93 / (8.6 * sh / 1080.0);
		if (chars < 4)
			chars = 4;
		int visible = bh * 0.92 / (19.0 * sh / 1080.0);
		if (visible < 1)
			visible = 1;
		m_Visible = visible;

		array<string> lines = Wrap(text, chars);
		m_LineCount = lines.Count();
		int maxScroll = Math.Max(0, lines.Count() - visible);
		if (text != m_LastText)
		{
			// typing: follow the end of the text
			if (focused && m_LastText != "#")
				m_Scroll = maxScroll;
			m_LastText = text;
		}
		m_Scroll = Math.Clamp(m_Scroll, 0, maxScroll);

		string shown = "";
		int last = Math.Min(lines.Count(), m_Scroll + visible);
		for (int i = m_Scroll; i < last; i++)
		{
			if (i > m_Scroll)
				shown += "\n";
			shown += lines[i];
		}
		if (focused && last == lines.Count())
			shown += "_";
		else if (last < lines.Count())
			shown += " ...";
		if (shown == m_Shown)
			return;
		m_Shown = shown;
		m_View.SetText(shown);
	}

	// the last letter cut in half (Backspace in the engine's edit box removes one byte, a Russian letter is two)
	static string DropTornTail(string text)
	{
		int len = text.Length();
		if (len == 0)
			return text;
		int lastByte = text.Substring(len - 1, 1).ToAscii();
		if (lastByte < 0)
			lastByte += 256;
		if (lastByte >= 192)
			return text.Substring(0, len - 1);
		if (lastByte >= 128)
		{
			int i = len - 1;
			int tail = 0;
			while (i >= 0 && tail < 4)
			{
				int c = text.Substring(i, 1).ToAscii();
				if (c < 0)
					c += 256;
				if (c < 128 || c >= 192)
					break;
				tail++;
				i--;
			}
			if (i < 0)
				return "";
			int lead = text.Substring(i, 1).ToAscii();
			if (lead < 0)
				lead += 256;
			int need = 0;
			if (lead >= 240)
				need = 3;
			else if (lead >= 224)
				need = 2;
			else if (lead >= 192)
				need = 1;
			if (tail < need)
				return text.Substring(0, i);
		}
		return text;
	}

	// lines of at most "chars" letters, broken at a space; a longer word is cut
	static array<string> Wrap(string text, int chars)
	{
		array<string> result = new array<string>();
		string rest = text;
		while (rest.LengthUtf8() > chars)
		{
			int cut = -1;
			for (int k = chars; k > chars / 2; k--)
			{
				if (rest.SubstringUtf8(k, 1) == " ")
				{
					cut = k;
					break;
				}
			}
			if (cut < 0)
			{
				result.Insert(rest.SubstringUtf8(0, chars));
				rest = rest.SubstringUtf8(chars, rest.LengthUtf8() - chars);
			}
			else
			{
				result.Insert(rest.SubstringUtf8(0, cut));
				rest = rest.SubstringUtf8(cut + 1, rest.LengthUtf8() - cut - 1);
			}
		}
		result.Insert(rest);
		return result;
	}
};

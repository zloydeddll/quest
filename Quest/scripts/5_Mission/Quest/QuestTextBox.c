// A text field whose text never runs out of its box: the engine's edit box does not scroll its text, so
// its own text is hidden and the text is drawn over it, broken into lines that fit (the KPK does the same).
// While typing, the line with the cursor | is shown (arrows, Home, End move it); the mouse wheel scrolls the lines.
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
	// where the engine's (hidden) cursor is, in letters: it cannot be asked, so it is followed: the arrows
	// move it, typing puts it after what was typed / removed
	int m_Caret = -1;
	bool m_WasFocused;
	int m_HeldKey;
	int m_HeldSince;
	int m_LastRepeat;
	// the engine does not always report the focus of a field inside a VPP window: the field clicked last
	// counts as the one being typed in
	bool m_Active;
	bool m_MouseWasDown;
	// a text that is only shown (labels, hints): no input, transparent box, broken into lines to fit
	bool m_Static;
	string m_StaticText;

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

	void MakeStatic(string text)
	{
		m_Static = true;
		m_StaticText = text;
		if (m_Input)
			m_Input.Show(false);
		if (m_Root)
			m_Root.SetColor(ARGB(0, 0, 0, 0));
		if (m_View)
			m_View.SetText(text);
		m_Shown = "#";
	}

	void SetStatic(string text)
	{
		m_StaticText = text;
		m_Shown = "#";
		m_LastText = "#";
		m_Scroll = 0;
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
		string text = m_StaticText;
		bool focused = false;
		if (!m_Static)
		{
			text = m_Input.GetText();
			string cleaned = DropTornTail(text);
			if (cleaned != text)
			{
				m_Input.SetText(cleaned);
				text = cleaned;
			}
			bool down = (GetMouseState(MouseState.LEFT) & MB_PRESSED_MASK) != 0;
			if (down && !m_MouseWasDown)
			{
				int mx;
				int my;
				GetMousePos(mx, my);
				float rx;
				float ry;
				float rw;
				float rh;
				m_Root.GetScreenPos(rx, ry);
				m_Root.GetScreenSize(rw, rh);
				m_Active = mx >= rx && mx <= rx + rw && my >= ry && my <= ry + rh;
			}
			m_MouseWasDown = down;
			if (m_LastText != "#" && text != m_LastText && !m_Active)
				m_Active = true;
			focused = GetFocus() == m_Input || m_Active;
		}
		int len = text.LengthUtf8();
		if (focused && !m_WasFocused)
			m_Caret = len;
		m_WasFocused = focused;
		if (focused)
		{
			if (m_LastText != "#" && text != m_LastText)
				m_Caret = CaretAfterEdit(m_LastText, text);
			else
				MoveCaretByKeys(len);
			m_Caret = Math.Clamp(m_Caret, 0, len);
		}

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

		// the cursor is a marker letter put into the text before it is broken into lines
		string marked = text;
		if (focused)
			marked = text.SubstringUtf8(0, m_Caret) + CARET + text.SubstringUtf8(m_Caret, len - m_Caret);
		array<string> lines = Wrap(marked, chars);
		m_LineCount = lines.Count();
		int maxScroll = Math.Max(0, lines.Count() - visible);
		int caretLine = -1;
		if (focused)
		{
			for (int cl = 0; cl < lines.Count(); cl++)
			{
				if (lines[cl].IndexOf(CARET) >= 0)
				{
					caretLine = cl;
					string withBar = lines[cl];
					withBar.Replace(CARET, "|");
					lines.Set(cl, withBar);
				}
			}
		}
		if (text != m_LastText || focused)
		{
			// keep the line with the cursor in sight
			if (caretLine >= 0)
			{
				if (caretLine < m_Scroll)
					m_Scroll = caretLine;
				else if (caretLine >= m_Scroll + visible)
					m_Scroll = caretLine - visible + 1;
			}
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
		if (last < lines.Count())
			shown += " ...";
		if (shown == m_Shown)
			return;
		m_Shown = shown;
		m_View.SetText(shown);
	}

	static const string CARET = "¦";

	// where the cursor stands after the text changed: right after the part that differs
	static int CaretAfterEdit(string before, string after)
	{
		int lenB = before.LengthUtf8();
		int lenA = after.LengthUtf8();
		int pre = 0;
		while (pre < lenB && pre < lenA && before.SubstringUtf8(pre, 1) == after.SubstringUtf8(pre, 1))
			pre++;
		int suf = 0;
		while (suf < lenB - pre && suf < lenA - pre && before.SubstringUtf8(lenB - 1 - suf, 1) == after.SubstringUtf8(lenA - 1 - suf, 1))
			suf++;
		return lenA - suf;
	}

	// arrows / Home / End; a held arrow repeats like in the engine's box
	protected void MoveCaretByKeys(int len)
	{
		int key = 0;
		if (KeyState(KeyCode.KC_LEFT))
			key = 1;
		else if (KeyState(KeyCode.KC_RIGHT))
			key = 2;
		else if (KeyState(KeyCode.KC_HOME))
			key = 3;
		else if (KeyState(KeyCode.KC_END))
			key = 4;
		int now = GetGame().GetTime();
		bool step = false;
		if (key != m_HeldKey)
		{
			m_HeldKey = key;
			m_HeldSince = now;
			m_LastRepeat = now;
			step = key != 0;
		}
		else if (key != 0 && now - m_HeldSince > 450 && now - m_LastRepeat > 40)
		{
			m_LastRepeat = now;
			step = true;
		}
		if (!step)
			return;
		if (key == 1)
			m_Caret--;
		else if (key == 2)
			m_Caret++;
		else if (key == 3)
			m_Caret = 0;
		else if (key == 4)
			m_Caret = len;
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
	// lines of the text (its own line breaks kept), each broken to fit
	static array<string> Wrap(string text, int chars)
	{
		array<string> result = new array<string>();
		array<string> paragraphs = new array<string>();
		text.Split("\n", paragraphs);
		if (paragraphs.Count() == 0)
			paragraphs.Insert("");
		foreach (string para : paragraphs)
		{
			array<string> part = WrapLine(para, chars);
			foreach (string partLine : part)
				result.Insert(partLine);
		}
		return result;
	}

	static array<string> WrapLine(string text, int chars)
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

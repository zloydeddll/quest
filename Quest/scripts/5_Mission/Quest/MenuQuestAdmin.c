// The «Quests» window of the VPPAdminTools panel: quest givers and quests.
// Button: VPP permission MenuQuestAdmin; the server checks Quest:Admin for every command.
modded class VPPAdminHud
{
	override void DefineButtons()
	{
		super.DefineButtons();
		// VPP shows at most 3 extra buttons and keeps a 64 px margin: with KPK, Psi Zones, Metro and Quests
		// the last ones did not fit. Up to 10 extra rows, no margin (on 1080p 4 extra rows fit).
		m_MaxExtraRows = 10;
		m_SafeScreenMargin = 0;
		InsertButton("MenuQuestAdmin", "Quests", "set:dayz_gui_vpp image:vpp_icon_players", "Квесты: квестовики, разговоры, задания и награды");
	}
};

class MenuQuestAdmin extends AdminHudSubMenu
{
	protected static const string DIR = "Quest/gui/layouts/";
	protected static const int TAB_NPC = 0;
	protected static const int TAB_QUEST = 1;
	protected static const int TAB_TALK = 2;

	protected bool m_Init;
	protected ref map<string, TextListboxWidget> m_Lists = new map<string, TextListboxWidget>();
	protected Widget m_Content;
	protected int m_Tab;
	protected ref array<Widget> m_TabNpc = new array<Widget>();
	protected ref array<Widget> m_TabQuest = new array<Widget>();
	protected ref array<Widget> m_TabTalk = new array<Widget>();
	protected ButtonWidget m_BtnTabNpc;
	protected ButtonWidget m_BtnTabTalk;
	protected ButtonWidget m_BtnTabQuest;
	protected TextWidget m_TalkHeader;
	protected TextWidget m_QuestHeader;
	protected TextWidget m_Status;
	protected int m_DataVer = -1;
	protected int m_MsgVer = -1;
	protected bool m_PickNewNpc;              // select the newest quest giver / quest when the data comes back
	protected bool m_PickNewQuest;

	// ---- quest givers
	protected TextListboxWidget m_NpcList;
	protected int m_NpcRow = -2;
	protected int m_NpcSelId;                 // id of the selected quest giver, 0 = none
	protected ButtonWidget m_BtnNewSurvivor;
	protected ButtonWidget m_BtnNewArea;
	protected ButtonWidget m_BtnNpcRefresh;
	protected EditBoxWidget m_EdNpcName;
	protected ButtonWidget m_BtnNpcKind;
	protected int m_NpcKind;
	protected EditBoxWidget m_EdNpcClass;
	protected EditBoxWidget m_EdNpcGear;
	protected EditBoxWidget m_EdNpcRadius;
	protected EditBoxWidget m_EdNpcScale;
	protected EditBoxWidget m_EdNpcHeight;
	protected EditBoxWidget m_EdNpcYaw;
	protected ButtonWidget m_BtnYawMine;
	protected ButtonWidget m_BtnYawFace;
	protected ButtonWidget m_BtnNpcSave;
	protected ButtonWidget m_BtnNpcMove;
	protected ButtonWidget m_BtnNpcDelete;
	protected bool m_NpcDelArm;

	// ---- conversation of the selected quest giver (a tree: lines of the quest giver, answers of the player)
	protected ref array<ref QuestNode> m_Nodes = new array<ref QuestNode>();
	protected bool m_RepeatTalk;
	protected TextListboxWidget m_NodeList;
	protected int m_NodeRow = -2;
	protected int m_NodeSelId;                // the line being edited
	protected EditBoxWidget m_EdNodeText;
	protected ButtonWidget m_BtnNodeNew;
	protected ButtonWidget m_BtnNodeDel;
	protected bool m_NodeDelArm;
	protected ButtonWidget m_BtnRepeatTalk;
	protected ButtonWidget m_BtnTalkSave;
	protected TextListboxWidget m_AnsList;
	protected int m_AnsRow = -2;
	protected EditBoxWidget m_EdAnswer;
	protected ButtonWidget m_BtnAnsNext;
	protected int m_AnsNext;
	protected ButtonWidget m_BtnAnsQuest;
	protected int m_AnsQuest;
	protected ButtonWidget m_BtnAnsAdd;
	protected ButtonWidget m_BtnAnsSet;
	protected ButtonWidget m_BtnAnsDel;

	// ---- quests
	protected TextListboxWidget m_QuestList;
	protected int m_QuestRow = -2;
	protected ref array<int> m_QuestRowIds = new array<int>();   // the list shows the quests of the selected quest giver
	protected int m_QuestSelId;
	protected ButtonWidget m_BtnNewQuest;
	protected ButtonWidget m_BtnQuestRefresh;
	protected EditBoxWidget m_EdTitle;
	protected ButtonWidget m_BtnQuestNpc;
	protected int m_QuestNpcId;
	protected ButtonWidget m_BtnRequires;
	protected int m_Requires;
	protected ButtonWidget m_BtnRepeat;
	protected bool m_Repeat;
	protected EditBoxWidget m_EdAsk;
	protected EditBoxWidget m_EdOffer;
	protected EditBoxWidget m_EdAccept;
	protected EditBoxWidget m_EdProgress;
	protected EditBoxWidget m_EdDone;
	protected ButtonWidget m_BtnQuestSave;
	protected ButtonWidget m_BtnQuestDelete;
	protected bool m_QuestDelArm;
	protected ButtonWidget m_BtnModeObj;
	protected ButtonWidget m_BtnModeRew;
	protected int m_LinesMode;                // 0 conditions, 1 rewards
	protected ref array<string> m_Objectives = new array<string>();
	protected ref array<string> m_Rewards = new array<string>();
	protected TextListboxWidget m_QuestLinesList;
	protected int m_QuestLineRow = -2;
	protected EditBoxWidget m_EdQuestLine;
	protected ButtonWidget m_BtnQLineAdd;
	protected ButtonWidget m_BtnQLineSet;
	protected ButtonWidget m_BtnQLineDel;
	protected ButtonWidget m_BtnPointHere;
	protected ButtonWidget m_BtnItemInHands;
	protected MultilineTextWidget m_QuestHelp;

	// text fields that keep long text inside the box (QuestTextBox)
	protected ref array<ref QuestTextBox> m_Boxes = new array<ref QuestTextBox>();
	protected ref array<int> m_BoxTabs = new array<int>();
	protected bool m_WinWasShown;
	protected int m_Built = -1;               // the tab whose widgets exist
	protected ref QuestNpc m_NpcDraft;        // the quest giver fields while their tab is closed
	protected ref QuestDef m_QuestDraft;      // the quest fields while their tab is closed

	// moving the selected quest giver by sliders, up to 5 m on each axis (applied when the mouse is released)
	protected static const float SLIDE_MAX = 5.0;
	protected ref array<Widget> m_SlideTracks = new array<Widget>();
	protected ref array<Widget> m_SlideKnobs = new array<Widget>();
	protected ref array<TextWidget> m_SlideLabels = new array<TextWidget>();
	protected float m_SlideOff[3];
	protected int m_DragAxis = -1;
	protected bool m_MouseWasDown;

	override void OnCreate(Widget RootW)
	{
		super.OnCreate(RootW);
		M_SUB_WIDGET = CreateWidgets(DIR + "questvpp_window.layout");
		M_SUB_WIDGET.SetHandler(this);
		m_TitlePanel = M_SUB_WIDGET.FindAnyWidget("Header");
		m_closeButton = ButtonWidget.Cast(M_SUB_WIDGET.FindAnyWidget("BtnClose"));
		m_Content = M_SUB_WIDGET.FindAnyWidget("Content");
		// one cursor bar and one measuring text shared by all the text fields of the window
		if (m_Content)
		{
			Widget sharedCaret = GetGame().GetWorkspace().CreateWidgets(DIR + "questvpp_caret.layout", m_Content);
			TextWidget sharedMeasure = TextWidget.Cast(GetGame().GetWorkspace().CreateWidgets(DIR + "questvpp_measure.layout", m_Content));
			QuestTextBox.SetShared(sharedCaret, sharedMeasure);
		}
		// the lists of the window layout are taken before anything else is added to the window
		if (m_Content)
		{
			array<string> listNames = {"ListNpcs", "ListNpcLines", "ListAnswers", "ListQuests", "ListQuestLines"};
			foreach (string listName : listNames)
				m_Lists.Set(listName, TextListboxWidget.Cast(m_Content.FindAnyWidget(listName)));
		}
		else
		{
			Print("[Quest] !!! Quests window: no Content in questvpp_window.layout");
		}

		m_BtnTabNpc = MkButton(-1, "Квестовики", 0.0, 0.0, 0.13, 0.05);
		m_BtnTabTalk = MkButton(-1, "Разговор", 0.135, 0.0, 0.13, 0.05);
		m_BtnTabQuest = MkButton(-1, "Задания", 0.27, 0.0, 0.13, 0.05);
		m_Status = MkLabel(-1, "", 0.415, 0.0, 0.585, 0.05);
		if (m_Status)
			m_Status.SetColor(ARGB(255, 233, 163, 61));

		// the lists live in the window layout and stay; the other widgets of a tab exist only while it is open
		// (the engine caps the widgets of all mods together: three tabs at once were too many)
		m_NpcList = ListWidget("ListNpcs");
		m_NodeList = ListWidget("ListNpcLines");
		m_AnsList = ListWidget("ListAnswers");
		m_QuestList = ListWidget("ListQuests");
		m_QuestLinesList = ListWidget("ListQuestLines");
		ShowTab(TAB_NPC);
		if (!m_NpcList || !m_QuestList || !m_NodeList || !m_AnsList || !m_QuestLinesList)
		{
			Print("[Quest] !!! Quests window: list widgets not created: npcs " + Has(m_NpcList) + ", lines " + Has(m_NodeList) + ", answers " + Has(m_AnsList) + ", quests " + Has(m_QuestList) + ", conditions " + Has(m_QuestLinesList));
			Say("Ошибка: списки не созданы, пересоберите мод");
			return;
		}
		ClearNpcFields();
		ClearQuestFields();
		m_Init = true;
		Print("[Quest] Quests window ready (v4: tabs built on demand)");
		QuestClient.AdminRequest();
	}

	// ================================================================= widget helpers (tab -1 = always shown)

	protected array<Widget> TabWidgets(int tab)
	{
		if (tab == TAB_QUEST)
			return m_TabQuest;
		if (tab == TAB_TALK)
			return m_TabTalk;
		return m_TabNpc;
	}

	protected void Box(int tab, float x, float y, float w, float h)
	{
		if (!m_Content)
			return;
		Widget b = GetGame().GetWorkspace().CreateWidgets(DIR + "questvpp_box.layout", m_Content);
		if (!b)
			return;
		b.SetPos(x - 0.002, y - 0.003);
		b.SetSize(w + 0.004, h + 0.006);
		if (tab >= 0)
			TabWidgets(tab).Insert(b);
	}

	protected Widget Make(int tab, string file, float x, float y, float w, float h)
	{
		if (!m_Content)
			return null;
		Widget wd = GetGame().GetWorkspace().CreateWidgets(DIR + file, m_Content);
		if (!wd)
			return null;
		wd.SetPos(x, y);
		wd.SetSize(w, h);
		if (tab >= 0)
			TabWidgets(tab).Insert(wd);
		return wd;
	}

	protected TextWidget MkLabel(int tab, string text, float x, float y, float w, float h)
	{
		TextWidget t = TextWidget.Cast(Make(tab, "questvpp_label.layout", x, y, w, h));
		if (t)
			t.SetText(text);
		return t;
	}

	protected MultilineTextWidget MkText(int tab, string text, float x, float y, float w, float h)
	{
		MultilineTextWidget t = MultilineTextWidget.Cast(Make(tab, "questvpp_mtext.layout", x, y, w, h));
		if (t)
			t.SetText(text);
		return t;
	}

	protected EditBoxWidget MkEdit(int tab, float x, float y, float w, float h)
	{
		return EditBoxWidget.Cast(Make(tab, "questvpp_edit.layout", x, y, w, h));
	}

	// a field for long text: the text is broken into lines inside the box, the wheel scrolls it
	protected EditBoxWidget MkLongEdit(int tab, float x, float y, float w, float h)
	{
		Widget root = Make(tab, "questvpp_tbox.layout", x, y, w, h);
		if (!root)
			return MkEdit(tab, x, y, w, h);
		QuestTextBox box = new QuestTextBox(root);
		if (!box.m_Input)
			return null;
		m_Boxes.Insert(box);
		m_BoxTabs.Insert(tab);
		return box.m_Input;
	}

	protected QuestTextBox BoxOf(Widget w)
	{
		foreach (QuestTextBox box : m_Boxes)
		{
			if (box.Owns(w))
				return box;
		}
		return null;
	}

	// a slider -SLIDE_MAX .. +SLIDE_MAX: the label, a track and a knob on it
	protected void MkSlider(int tab, float lx, float lw, float x, float y, float w, float h)
	{
		TextWidget label = MkLabel(tab, "", lx, y, lw, h);
		Widget track = Make(tab, "questvpp_box.layout", x, y + h * 0.35, w, h * 0.3);
		Widget knob = Make(tab, "questvpp_box.layout", x + w * 0.5 - 0.004, y, 0.008, h);
		if (knob)
			knob.SetColor(ARGB(255, 233, 163, 61));
		m_SlideLabels.Insert(label);
		m_SlideTracks.Insert(track);
		m_SlideKnobs.Insert(knob);
	}

	protected void UpdateSlider(int axis)
	{
		if (axis < 0 || axis >= m_SlideLabels.Count())
			return;
		string axisName = "X";
		if (axis == 1)
			axisName = "Y (высота)";
		else if (axis == 2)
			axisName = "Z";
		float off = m_SlideOff[axis];
		string sign = "";
		if (off > 0)
			sign = "+";
		TextWidget label = m_SlideLabels[axis];
		if (label)
			label.SetText("Сдвиг " + axisName + ": " + sign + Fmt(off) + " м");
		Widget track = m_SlideTracks[axis];
		Widget knob = m_SlideKnobs[axis];
		if (!track || !knob)
			return;
		float tx;
		float ty;
		float tw;
		float th;
		track.GetPos(tx, ty);
		track.GetSize(tw, th);
		float kx;
		float ky;
		knob.GetPos(kx, ky);
		float frac = (off + SLIDE_MAX) / (2 * SLIDE_MAX);
		knob.SetPos(tx + tw * frac - 0.004, ky);
	}

	protected void ResetSliders()
	{
		m_DragAxis = -1;
		for (int a = 0; a < 3; a++)
		{
			m_SlideOff[a] = 0;
			UpdateSlider(a);
		}
	}

	// dragging a knob: the mouse is pressed on a track; released = the quest giver is moved and saved
	protected void UpdateDrag()
	{
		bool down = (GetMouseState(MouseState.LEFT) & MB_PRESSED_MASK) != 0;
		int mx;
		int my;
		GetMousePos(mx, my);
		if (m_SlideTracks.Count() < 3)
		{
			m_DragAxis = -1;
			m_MouseWasDown = down;
			return;
		}
		if (down && !m_MouseWasDown && m_Tab == TAB_NPC && m_NpcSelId > 0)
		{
			for (int a = 0; a < 3; a++)
			{
				Widget track = m_SlideTracks[a];
				if (!track || !track.IsVisible())
					continue;
				float sx;
				float sy;
				float sw;
				float sh;
				track.GetScreenPos(sx, sy);
				track.GetScreenSize(sw, sh);
				// the track is thin: a click a little above or below it counts too
				if (mx >= sx - 6 && mx <= sx + sw + 6 && my >= sy - sh * 1.5 && my <= sy + sh * 2.5)
					m_DragAxis = a;
			}
		}
		if (down && m_DragAxis >= 0)
		{
			Widget dragged = m_SlideTracks[m_DragAxis];
			float dx;
			float dy;
			float dw;
			float dh;
			dragged.GetScreenPos(dx, dy);
			dragged.GetScreenSize(dw, dh);
			float frac = 0.5;
			if (dw > 0)
				frac = Math.Clamp((mx - dx) / dw, 0, 1);
			float off = Math.Round((frac * 2 - 1) * SLIDE_MAX * 10) / 10.0;
			if (off != m_SlideOff[m_DragAxis])
			{
				m_SlideOff[m_DragAxis] = off;
				UpdateSlider(m_DragAxis);
			}
		}
		if (!down && m_DragAxis >= 0)
		{
			m_DragAxis = -1;
			ApplySliders();
		}
		m_MouseWasDown = down;
	}

	protected void ApplySliders()
	{
		QuestNpc old = SelectedNpc();
		if (!old)
			return;
		if (m_SlideOff[0] == 0 && m_SlideOff[1] == 0 && m_SlideOff[2] == 0)
			return;
		QuestNpc moved = NpcFromFields();
		vector pos = old.Pos;
		pos[0] = pos[0] + m_SlideOff[0];
		pos[1] = pos[1] + m_SlideOff[1];
		pos[2] = pos[2] + m_SlideOff[2];
		moved.Pos = pos;
		QuestClient.AdminSaveNpc(moved, false);
		Say("Квестовик сдвинут, сохраняю...");
	}

	override bool OnMouseWheel(Widget w, int x, int y, int wheel)
	{
		QuestTextBox box = BoxOf(w);
		if (box)
		{
			if (wheel > 0)
				box.Scroll(-1);
			else
				box.Scroll(1);
			return true;
		}
		return super.OnMouseWheel(w, x, y, wheel);
	}

	protected ButtonWidget MkButton(int tab, string text, float x, float y, float w, float h)
	{
		ButtonWidget b = ButtonWidget.Cast(Make(tab, "questvpp_button.layout", x, y, w, h));
		SetText(b, text);
		return b;
	}

	// the lists live in questvpp_window.layout itself
	// a list of the window layout (or, when this build's layout lacks it, a list of its own, made once)
	protected TextListboxWidget ListWidget(string name)
	{
		TextListboxWidget list;
		if (m_Lists.Find(name, list) && list)
			return list;
		if (!m_Content)
			return null;
		list = TextListboxWidget.Cast(m_Content.FindAnyWidget(name));
		if (!list)
		{
			list = TextListboxWidget.Cast(GetGame().GetWorkspace().CreateWidgets(DIR + "questvpp_list.layout", m_Content));
			Print("[Quest] Quests window: list " + name + " not in questvpp_window.layout, created separately: " + Has(list));
		}
		if (list)
			list.Show(false);
		m_Lists.Set(name, list);
		return list;
	}

	protected TextListboxWidget MkList(int tab, string name, float x, float y, float w, float h)
	{
		TextListboxWidget list = ListWidget(name);
		if (!list)
			return null;
		list.SetPos(x, y);
		list.SetSize(w, h);
		list.Show(true);
		if (tab >= 0)
			TabWidgets(tab).Insert(list);
		return list;
	}

	protected bool IsList(Widget w)
	{
		foreach (string ln, TextListboxWidget lw : m_Lists)
		{
			if (lw == w)
				return true;
		}
		return false;
	}

	protected void SetText(ButtonWidget b, string text)
	{
		if (!b)
			return;
		TextWidget t = TextWidget.Cast(b.FindAnyWidget("Label"));
		if (t)
			t.SetText(text);
	}

	protected void SetEdit(EditBoxWidget e, string text)
	{
		if (!e)
			return;
		e.SetText(text);
		QuestTextBox box = BoxOf(e);
		if (box)
			box.Reset();
	}

	protected string Val(EditBoxWidget e)
	{
		if (!e)
			return "";
		string t = e.GetText();
		t.TrimInPlace();
		return t;
	}

	protected float Num(EditBoxWidget e, float def)
	{
		string t = Val(e);
		t.Replace(",", ".");
		if (t == "")
			return def;
		return t.ToFloat();
	}

	protected string Has(Widget w)
	{
		if (w)
			return "да";
		return "НЕТ";
	}

	protected string Fmt(float v)
	{
		return (Math.Round(v * 100) / 100.0).ToString();
	}

	protected void Say(string text)
	{
		if (m_Status)
			m_Status.SetText(text);
	}

	protected void ShowTab(int tab)
	{
		if (m_Built != tab)
		{
			LeaveTab(m_Built);
			DestroyTab(m_Built);
			m_Built = tab;
			if (tab == TAB_NPC)
				BuildNpcTab();
			else if (tab == TAB_TALK)
				BuildTalkTab();
			else
				BuildQuestTab();
			EnterTab(tab);
		}
		m_Tab = tab;
		foreach (Widget wn : m_TabNpc)
		{
			if (wn)
				wn.Show(tab == TAB_NPC);
		}
		foreach (Widget wq : m_TabQuest)
		{
			if (wq)
				wq.Show(tab == TAB_QUEST);
		}
		foreach (Widget wt : m_TabTalk)
		{
			if (wt)
				wt.Show(tab == TAB_TALK);
		}
		UpdateHeaders();
		if (tab == TAB_QUEST)
			FillQuestList();
	}

	// what was typed in a tab is kept while it is closed
	protected void LeaveTab(int tab)
	{
		if (tab == TAB_NPC && m_EdNpcName && m_NpcSelId > 0)
			m_NpcDraft = NpcFromFields();
		else if (tab == TAB_TALK)
			StoreNodeText();
		else if (tab == TAB_QUEST && m_EdTitle)
			m_QuestDraft = QuestFromFields();
	}

	protected void EnterTab(int tab)
	{
		if (tab == TAB_NPC)
		{
			QuestNpc shownNpc = SelectedNpc();
			if (m_NpcDraft && m_NpcDraft.Id == m_NpcSelId)
				shownNpc = m_NpcDraft;
			if (shownNpc)
				FillNpcEdits(shownNpc);
			else
				FillNpcEdits(new QuestNpc());
			m_NpcDraft = null;
			for (int ax = 0; ax < 3; ax++)
				UpdateSlider(ax);
		}
		else if (tab == TAB_TALK)
		{
			FillTalk();
		}
		else
		{
			QuestDef shownQ = SelectedQuest();
			if (m_QuestDraft && m_QuestDraft.Id == m_QuestSelId)
				shownQ = m_QuestDraft;
			FillQuestEdits(shownQ);
			m_QuestDraft = null;
			UpdateQuestButtons();
			SetLinesMode(m_LinesMode);
			FillQuestList();
		}
	}

	protected void DestroyTab(int tab)
	{
		if (tab < 0)
			return;
		if (QuestTextBox.s_Caret)
			QuestTextBox.s_Caret.Show(false);
		array<Widget> widgets = TabWidgets(tab);
		foreach (Widget gone : widgets)
		{
			if (!gone)
				continue;
			if (IsList(gone))
				gone.Show(false);
			else
				gone.Unlink();
		}
		widgets.Clear();
		for (int b = m_Boxes.Count() - 1; b >= 0; b--)
		{
			if (m_BoxTabs[b] == tab)
			{
				m_Boxes.Remove(b);
				m_BoxTabs.Remove(b);
			}
		}
		if (tab == TAB_NPC)
		{
			m_SlideTracks.Clear();
			m_SlideKnobs.Clear();
			m_SlideLabels.Clear();
			m_DragAxis = -1;
			m_BtnNewSurvivor = null;
			m_BtnNewArea = null;
			m_BtnNpcRefresh = null;
			m_EdNpcName = null;
			m_BtnNpcKind = null;
			m_EdNpcClass = null;
			m_EdNpcGear = null;
			m_EdNpcRadius = null;
			m_EdNpcScale = null;
			m_EdNpcHeight = null;
			m_EdNpcYaw = null;
			m_BtnYawMine = null;
			m_BtnYawFace = null;
			m_BtnNpcSave = null;
			m_BtnNpcMove = null;
			m_BtnNpcDelete = null;
		}
		else if (tab == TAB_TALK)
		{
			m_TalkHeader = null;
			m_BtnNodeNew = null;
			m_BtnNodeDel = null;
			m_BtnRepeatTalk = null;
			m_BtnTalkSave = null;
			m_EdNodeText = null;
			m_EdAnswer = null;
			m_BtnAnsNext = null;
			m_BtnAnsQuest = null;
			m_BtnAnsAdd = null;
			m_BtnAnsSet = null;
			m_BtnAnsDel = null;
		}
		else
		{
			m_QuestHeader = null;
			m_BtnNewQuest = null;
			m_BtnQuestRefresh = null;
			m_EdTitle = null;
			m_BtnQuestNpc = null;
			m_BtnRequires = null;
			m_BtnRepeat = null;
			m_EdAsk = null;
			m_EdOffer = null;
			m_EdAccept = null;
			m_EdProgress = null;
			m_EdDone = null;
			m_BtnQuestSave = null;
			m_BtnQuestDelete = null;
			m_BtnModeObj = null;
			m_BtnModeRew = null;
			m_EdQuestLine = null;
			m_BtnQLineAdd = null;
			m_BtnQLineSet = null;
			m_BtnQLineDel = null;
			m_BtnPointHere = null;
			m_BtnItemInHands = null;
			m_QuestHelp = null;
		}
	}

	// «Разговор» and «Задания» belong to the quest giver selected on the first tab
	protected void UpdateHeaders()
	{
		QuestNpc n = SelectedNpc();
		string who = "квестовик не выбран — выберите его на вкладке «Квестовики»";
		if (n)
			who = "#" + n.Id + " " + n.Name;
		if (m_TalkHeader)
			m_TalkHeader.SetText("Разговор: " + who);
		if (m_QuestHeader)
		{
			if (n)
				m_QuestHeader.SetText("Задания: " + who);
			else
				m_QuestHeader.SetText("Все задания (квестовик не выбран)");
		}
	}

	// ================================================================= quest givers tab

	protected void BuildNpcTab()
	{
		int T = TAB_NPC;
		MkLabel(T, "Квестовики", 0.0, 0.065, 0.28, 0.04);
		m_NpcList = MkList(T, "ListNpcs", 0.0, 0.11, 0.28, 0.66);
		m_BtnNewSurvivor = MkButton(T, "Новый сюрвик здесь", 0.0, 0.79, 0.28, 0.05);
		m_BtnNewArea = MkButton(T, "Новая зона разговора здесь", 0.0, 0.85, 0.28, 0.05);
		m_BtnNpcRefresh = MkButton(T, "Обновить", 0.0, 0.91, 0.28, 0.05);

		float lx = 0.3;
		float lw = 0.135;
		float ix = 0.44;
		float iw = 0.2;
		float h = 0.044;
		MkLabel(T, "Имя", lx, 0.065, lw, h);
		m_EdNpcName = MkLongEdit(T, ix, 0.065, iw, h);
		MkLabel(T, "Тип", lx, 0.115, lw, h);
		m_BtnNpcKind = MkButton(T, "", ix, 0.115, iw, h);
		MkLabel(T, "Класс сюрвика", lx, 0.165, lw, h);
		m_EdNpcClass = MkLongEdit(T, ix, 0.165, iw, h);
		MkLabel(T, "Одежда (через запятую)", lx, 0.215, lw, h);
		m_EdNpcGear = MkLongEdit(T, ix, 0.215, iw, 0.07);
		MkLabel(T, "Радиус, м", lx, 0.295, lw, h);
		m_EdNpcRadius = MkEdit(T, ix, 0.295, iw, h);
		MkLabel(T, "Размер (1 = обычный)", lx, 0.345, lw, h);
		m_EdNpcScale = MkEdit(T, ix, 0.345, iw, h);
		MkLabel(T, "Высота, м (+/-)", lx, 0.395, lw, h);
		m_EdNpcHeight = MkEdit(T, ix, 0.395, iw, h);
		MkLabel(T, "Взгляд, °", lx, 0.445, lw, h);
		m_EdNpcYaw = MkEdit(T, ix, 0.445, 0.06, h);
		m_BtnYawMine = MkButton(T, "Как я", ix + 0.065, 0.445, 0.065, h);
		m_BtnYawFace = MkButton(T, "Ко мне", ix + 0.135, 0.445, 0.065, h);
		MkSlider(T, lx, lw, ix, 0.51, iw, 0.04);
		MkSlider(T, lx, lw, ix, 0.56, iw, 0.04);
		MkSlider(T, lx, lw, ix, 0.61, iw, 0.04);

		m_BtnNpcSave = MkButton(T, "Сохранить", lx, 0.755, 0.168, 0.05);
		m_BtnNpcMove = MkButton(T, "Переместить сюда", lx + 0.172, 0.755, 0.168, 0.05);
		m_BtnNpcDelete = MkButton(T, "Удалить квестовика", lx, 0.812, 0.34, 0.05);
		MkText(T, "Ползунки двигают квестовика до 5 м по осям: отпустите мышь — он встанет на новое место. Зона разговора: невидимый квестовик, «Поговорить» внутри радиуса.", lx, 0.875, 0.34, 0.1);

		float rx = 0.655;
		float rw = 0.345;
		MkText(T, "Как работать:\n1. Выберите квестовика в списке (или создайте нового).\n2. Здесь — внешность, одежда и место.\n3. Вкладка «Разговор» — что он говорит и какие ответы есть у игрока; ответ может дать задание.\n4. Вкладка «Задания» — только задания этого квестовика.", rx, 0.065, rw, 0.4);
	}

	protected QuestNpc SelectedNpc()
	{
		foreach (QuestNpc n : QuestClient.s_AdminNpcs)
		{
			if (n.Id == m_NpcSelId)
				return n;
		}
		return null;
	}

	protected QuestNpc NpcById(int id)
	{
		foreach (QuestNpc n : QuestClient.s_AdminNpcs)
		{
			if (n.Id == id)
				return n;
		}
		return null;
	}

	protected string KindText(int kind)
	{
		if (kind == QuestNpcKind.AREA)
			return "зона разговора";
		return "сюрвик";
	}

	protected void FillNpcList()
	{
		if (!m_NpcList)
			return;
		m_NpcList.ClearItems();
		int sel = -1;
		for (int i = 0; i < QuestClient.s_AdminNpcs.Count(); i++)
		{
			QuestNpc n = QuestClient.s_AdminNpcs[i];
			m_NpcList.AddItem("#" + n.Id + "  " + n.Name + "  (" + KindText(n.Kind) + ")", null, 0);
			if (n.Id == m_NpcSelId)
				sel = i;
		}
		if (sel >= 0)
			m_NpcList.SelectRow(sel);
		m_NpcRow = m_NpcList.GetSelectedRow();
	}

	protected void ClearNpcFields()
	{
		m_NpcSelId = 0;
		m_NpcDraft = null;
		ResetSliders();
		QuestNpc blank = new QuestNpc();
		blank.Kind = QuestNpcKind.SURVIVOR;
		blank.Name = "";
		blank.ClassName = "SurvivorM_Mirek";
		blank.Gear = "";
		blank.Radius = 3;
		blank.Scale = 1;
		blank.Height = 0;
		blank.Yaw = 0;
		FillNpcEdits(blank);
		m_Nodes.Clear();
		m_RepeatTalk = false;
		m_NodeSelId = 0;
		FillTalk();
		UpdateHeaders();
	}

	protected void LoadNpcFields(QuestNpc n)
	{
		if (!n)
		{
			ClearNpcFields();
			return;
		}
		m_NpcSelId = n.Id;
		m_NpcDraft = null;
		ResetSliders();
		FillNpcEdits(n);
		// a copy of the conversation: edited here, sent with «Сохранить»
		int keepNode = m_NodeSelId;
		m_Nodes.Clear();
		if (n.Nodes)
		{
			foreach (QuestNode src : n.Nodes)
				m_Nodes.Insert(CopyNode(src));
		}
		if (m_Nodes.Count() == 0)
		{
			QuestNode first = new QuestNode();
			first.Id = 1;
			first.Text = n.Greeting;
			m_Nodes.Insert(first);
		}
		m_RepeatTalk = n.RepeatTalk;
		m_NodeSelId = 0;
		if (FindNode(keepNode))
			m_NodeSelId = keepNode;
		else
			m_NodeSelId = m_Nodes[0].Id;
		FillTalk();
		UpdateHeaders();
	}

	// the quest giver fields (their tab may be closed: then what they held)
	protected void FillNpcEdits(QuestNpc n)
	{
		m_NpcKind = n.Kind;
		SetText(m_BtnNpcKind, KindText(m_NpcKind));
		SetEdit(m_EdNpcName, n.Name);
		SetEdit(m_EdNpcClass, n.ClassName);
		SetEdit(m_EdNpcGear, n.Gear);
		SetEdit(m_EdNpcRadius, Fmt(n.Radius));
		SetEdit(m_EdNpcScale, Fmt(n.Scale));
		SetEdit(m_EdNpcHeight, Fmt(n.Height));
		SetEdit(m_EdNpcYaw, Math.Round(n.Yaw).ToString());
	}

	protected QuestNpc NpcFromFields()
	{
		QuestNpc n = new QuestNpc();
		QuestNpc old = SelectedNpc();
		n.Id = m_NpcSelId;
		if (old)
			n.Pos = old.Pos;
		if (!m_EdNpcName)
		{
			// the tab is closed: the values kept from it, or the saved ones
			QuestNpc src = old;
			if (m_NpcDraft && m_NpcDraft.Id == m_NpcSelId)
				src = m_NpcDraft;
			if (src)
			{
				n.Name = src.Name;
				n.Kind = src.Kind;
				n.ClassName = src.ClassName;
				n.Gear = src.Gear;
				n.Radius = src.Radius;
				n.Scale = src.Scale;
				n.Height = src.Height;
				n.Yaw = src.Yaw;
			}
			AddTalkTo(n);
			return n;
		}
		n.Name = Val(m_EdNpcName);
		if (n.Name == "")
			n.Name = "Квестовик";
		n.Kind = m_NpcKind;
		n.ClassName = Val(m_EdNpcClass);
		if (n.ClassName == "")
			n.ClassName = "SurvivorM_Mirek";
		n.Gear = Val(m_EdNpcGear);
		n.Radius = Num(m_EdNpcRadius, 3);
		n.Scale = Num(m_EdNpcScale, 1);
		n.Height = Num(m_EdNpcHeight, 0);
		n.Yaw = Num(m_EdNpcYaw, 0);
		AddTalkTo(n);
		return n;
	}

	protected void AddTalkTo(QuestNpc n)
	{
		StoreNodeText();
		foreach (QuestNode node : m_Nodes)
			n.Nodes.Insert(CopyNode(node));
		n.RepeatTalk = m_RepeatTalk;
		n.Greeting = "Здравствуй, сталкер. Чего хотел?";
		if (n.Nodes.Count() > 0 && n.Nodes[0].Text != "")
			n.Greeting = n.Nodes[0].Text;
	}

	protected float MyYaw()
	{
		PlayerBase me = PlayerBase.Cast(GetGame().GetPlayer());
		if (!me)
			return 0;
		vector o = me.GetOrientation();
		return o[0];
	}

	// ================================================================= conversation tab

	protected void BuildTalkTab()
	{
		int T = TAB_TALK;
		float h = 0.044;
		m_TalkHeader = MkLabel(T, "", 0.0, 0.055, 1.0, 0.04);
		MkLabel(T, "Реплики квестовика (первая — начало)", 0.0, 0.1, 0.28, 0.04);
		m_NodeList = MkList(T, "ListNpcLines", 0.0, 0.145, 0.28, 0.56);
		m_BtnNodeNew = MkButton(T, "Новая реплика", 0.0, 0.72, 0.138, 0.05);
		m_BtnNodeDel = MkButton(T, "Удалить реплику", 0.142, 0.72, 0.138, 0.05);
		m_BtnRepeatTalk = MkButton(T, "", 0.0, 0.78, 0.28, 0.05);
		m_BtnTalkSave = MkButton(T, "Сохранить разговор", 0.0, 0.84, 0.28, 0.06);

		float mx = 0.3;
		float mw = 0.34;
		MkLabel(T, "Квестовик говорит:", mx, 0.1, mw, 0.04);
		m_EdNodeText = MkLongEdit(T, mx, 0.145, mw, 0.25);
		MkText(T, "Как устроен разговор:\n• Игрок подходит — квестовик говорит первую реплику.\n• Справа — ответы игрока на выбранную реплику. Ответ ведёт к другой реплике («Ведёт к») и/или даёт задание («Даёт задание»).\n• Реплика без ответов заканчивает разговор: дальше квестовик показывает свои задания (те, что не привязаны к ответам).\n• «Разговор повторяется: нет» — после первого прохода игрок сразу видит задания. «да» — у квестовика есть «Поговорить ещё раз».\nЗадание для ответа создайте на вкладке «Задания».", mx, 0.41, mw, 0.56);

		float rx = 0.655;
		float rw = 0.345;
		float lw = 0.11;
		MkLabel(T, "Ответы игрока на эту реплику", rx, 0.1, rw, 0.04);
		m_AnsList = MkList(T, "ListAnswers", rx, 0.145, rw, 0.34);
		MkLabel(T, "Текст ответа", rx, 0.5, rw, 0.04);
		m_EdAnswer = MkLongEdit(T, rx, 0.54, rw, 0.07);
		MkLabel(T, "Ведёт к", rx, 0.625, lw, h);
		m_BtnAnsNext = MkButton(T, "", rx + lw, 0.625, rw - lw, h);
		MkLabel(T, "Даёт задание", rx, 0.675, lw, h);
		m_BtnAnsQuest = MkButton(T, "", rx + lw, 0.675, rw - lw, h);
		float tw = 0.111;
		m_BtnAnsAdd = MkButton(T, "Добавить", rx, 0.735, tw, h);
		m_BtnAnsSet = MkButton(T, "Заменить", rx + tw + 0.006, 0.735, tw, h);
		m_BtnAnsDel = MkButton(T, "Удалить", rx + 2 * (tw + 0.006), 0.735, tw, h);
		MkText(T, "Кнопки «Ведёт к» и «Даёт задание» перебирают варианты по нажатию. После правок — «Сохранить разговор».", rx, 0.8, rw, 0.17);
	}

	protected QuestNode CopyNode(QuestNode src)
	{
		QuestNode dst = new QuestNode();
		dst.Id = src.Id;
		dst.Text = src.Text;
		if (src.Answers)
		{
			foreach (QuestAnswer a : src.Answers)
			{
				QuestAnswer b = new QuestAnswer();
				b.Text = a.Text;
				b.Next = a.Next;
				b.QuestId = a.QuestId;
				dst.Answers.Insert(b);
			}
		}
		return dst;
	}

	protected QuestNode FindNode(int id)
	{
		if (id <= 0)
			return null;
		foreach (QuestNode node : m_Nodes)
		{
			if (node.Id == id)
				return node;
		}
		return null;
	}

	protected string Short(string text, int len)
	{
		string one = text;
		one.Replace("\n", " ");
		if (one == "")
			return "(пусто)";
		if (one.LengthUtf8() > len)
			return one.SubstringUtf8(0, len) + "...";
		return one;
	}

	protected string NodeName(int id)
	{
		QuestNode node = FindNode(id);
		if (!node)
			return "конец разговора (задания)";
		return "реплика #" + id + ": " + Short(node.Text, 30);
	}

	protected string QuestName(int id)
	{
		QuestDef q = QuestById(id);
		if (!q)
			return "нет";
		string title = q.Title;
		if (title == "")
			title = "(без названия)";
		return "#" + q.Id + " " + title;
	}

	// the text being edited goes back into its line (before switching lines or saving)
	protected void StoreNodeText()
	{
		QuestNode node = FindNode(m_NodeSelId);
		if (node && m_EdNodeText)
			node.Text = Val(m_EdNodeText);
	}

	protected void FillTalk()
	{
		if (m_BtnRepeatTalk)
		{
			if (m_RepeatTalk)
				SetText(m_BtnRepeatTalk, "Разговор повторяется: да");
			else
				SetText(m_BtnRepeatTalk, "Разговор повторяется: нет");
		}
		if (!m_NodeList)
			return;
		m_NodeList.ClearItems();
		int sel = -1;
		for (int i = 0; i < m_Nodes.Count(); i++)
		{
			QuestNode node = m_Nodes[i];
			string row = "#" + node.Id + "  " + Short(node.Text, 34);
			if (node.Answers.Count() > 0)
				row += "  [" + node.Answers.Count() + " отв.]";
			else
				row += "  [конец]";
			m_NodeList.AddItem(row, null, 0);
			if (node.Id == m_NodeSelId)
				sel = i;
		}
		if (sel >= 0)
			m_NodeList.SelectRow(sel);
		m_NodeRow = m_NodeList.GetSelectedRow();
		QuestNode cur = FindNode(m_NodeSelId);
		if (cur)
			SetEdit(m_EdNodeText, cur.Text);
		else
			SetEdit(m_EdNodeText, "");
		FillAnswers();
	}

	protected void FillAnswers()
	{
		m_NodeDelArm = false;
		SetText(m_BtnNodeDel, "Удалить реплику");
		if (!m_AnsList)
			return;
		m_AnsList.ClearItems();
		QuestNode node = FindNode(m_NodeSelId);
		if (node)
		{
			foreach (QuestAnswer a : node.Answers)
			{
				string row = Short(a.Text, 26) + "  → ";
				if (FindNode(a.Next))
					row += "#" + a.Next;
				else
					row += "конец";
				if (a.QuestId > 0)
					row += "  [задание " + QuestName(a.QuestId) + "]";
				m_AnsList.AddItem(row, null, 0);
			}
		}
		m_AnsRow = -1;
		m_AnsNext = 0;
		m_AnsQuest = 0;
		SetEdit(m_EdAnswer, "");
		UpdateAnswerButtons();
	}

	protected void UpdateAnswerButtons()
	{
		SetText(m_BtnAnsNext, NodeName(m_AnsNext));
		SetText(m_BtnAnsQuest, QuestName(m_AnsQuest));
	}

	// «Ведёт к»: end -> line 1 -> line 2 ... -> end (the line being edited is skipped)
	protected int NextAnsNode(int current)
	{
		int start = -1;
		for (int i = 0; i < m_Nodes.Count(); i++)
		{
			if (m_Nodes[i].Id == current)
				start = i;
		}
		for (int k = start + 1; k < m_Nodes.Count(); k++)
		{
			if (m_Nodes[k].Id != m_NodeSelId)
				return m_Nodes[k].Id;
		}
		return 0;
	}

	// «Даёт задание»: none -> the quests of this quest giver -> none
	protected int NextAnsQuest(int current)
	{
		array<ref QuestDef> list = QuestClient.s_AdminQuests;
		int start = -1;
		for (int i = 0; i < list.Count(); i++)
		{
			if (list[i].Id == current)
				start = i;
		}
		for (int k = start + 1; k < list.Count(); k++)
		{
			if (list[k].NpcId == m_NpcSelId)
				return list[k].Id;
		}
		return 0;
	}

	protected void SelectNode(int id)
	{
		StoreNodeText();
		m_NodeSelId = id;
		FillTalk();
	}

	protected bool TalkClick(Widget w)
	{
		if (w == m_BtnRepeatTalk)
		{
			m_RepeatTalk = !m_RepeatTalk;
			FillTalk();
			Say("Не забудьте «Сохранить разговор»");
			return true;
		}
		if (w != m_BtnNodeNew && w != m_BtnNodeDel && w != m_BtnTalkSave && w != m_BtnAnsNext && w != m_BtnAnsQuest && w != m_BtnAnsAdd && w != m_BtnAnsSet && w != m_BtnAnsDel)
			return false;
		if (m_NpcSelId == 0)
		{
			Say("Сначала выберите квестовика на вкладке «Квестовики»");
			return true;
		}
		if (w == m_BtnTalkSave)
		{
			QuestClient.AdminSaveNpc(NpcFromFields(), false);
			Say("Сохраняю разговор...");
			return true;
		}
		if (w == m_BtnNodeNew)
		{
			StoreNodeText();
			int newId = 1;
			foreach (QuestNode had : m_Nodes)
			{
				if (had.Id >= newId)
					newId = had.Id + 1;
			}
			QuestNode created = new QuestNode();
			created.Id = newId;
			m_Nodes.Insert(created);
			m_NodeSelId = newId;
			FillTalk();
			Say("Реплика #" + newId + " добавлена: впишите текст, потом привяжите её к ответу («Ведёт к»)");
			return true;
		}
		if (w == m_BtnNodeDel)
		{
			QuestNode gone = FindNode(m_NodeSelId);
			if (!gone)
				return true;
			if (m_Nodes.Count() <= 1)
			{
				Say("Первую реплику удалить нельзя — измените её текст");
				return true;
			}
			if (!m_NodeDelArm)
			{
				m_NodeDelArm = true;
				SetText(m_BtnNodeDel, "ТОЧНО удалить?");
				return true;
			}
			m_Nodes.RemoveItem(gone);
			// answers that led to it now end the conversation
			foreach (QuestNode other : m_Nodes)
			{
				foreach (QuestAnswer pointing : other.Answers)
				{
					if (pointing.Next == gone.Id)
						pointing.Next = 0;
				}
			}
			m_NodeSelId = m_Nodes[0].Id;
			FillTalk();
			Say("Реплика удалена: не забудьте «Сохранить разговор»");
			return true;
		}
		QuestNode node = FindNode(m_NodeSelId);
		if (!node)
		{
			Say("Выберите реплику слева");
			return true;
		}
		if (w == m_BtnAnsNext)
		{
			m_AnsNext = NextAnsNode(m_AnsNext);
			UpdateAnswerButtons();
			return true;
		}
		if (w == m_BtnAnsQuest)
		{
			m_AnsQuest = NextAnsQuest(m_AnsQuest);
			if (m_AnsQuest == 0 && QuestClient.s_AdminQuests.Count() > 0 && NextAnsQuest(0) == 0)
				Say("У этого квестовика нет заданий: создайте на вкладке «Задания»");
			UpdateAnswerButtons();
			return true;
		}
		if (w == m_BtnAnsAdd || w == m_BtnAnsSet)
		{
			string text = Val(m_EdAnswer);
			if (text == "")
			{
				Say("Впишите текст ответа");
				return true;
			}
			StoreNodeText();
			QuestAnswer a = null;
			if (w == m_BtnAnsSet && m_AnsRow >= 0 && m_AnsRow < node.Answers.Count())
				a = node.Answers[m_AnsRow];
			if (!a)
			{
				if (node.Answers.Count() >= QUEST_MAX_ANSWERS - 1)
				{
					Say("Не больше " + (QUEST_MAX_ANSWERS - 1) + " ответов на реплику");
					return true;
				}
				a = new QuestAnswer();
				node.Answers.Insert(a);
			}
			a.Text = text;
			a.Next = m_AnsNext;
			a.QuestId = m_AnsQuest;
			FillTalk();
			Say("Ответ записан: не забудьте «Сохранить разговор»");
			return true;
		}
		if (w == m_BtnAnsDel)
		{
			if (m_AnsRow >= 0 && m_AnsRow < node.Answers.Count())
			{
				StoreNodeText();
				node.Answers.Remove(m_AnsRow);
				FillTalk();
				Say("Ответ удалён: не забудьте «Сохранить разговор»");
			}
			return true;
		}
		return false;
	}

	protected void UpdateTalkSelection()
	{
		int nr = m_NodeList.GetSelectedRow();
		if (nr != m_NodeRow)
		{
			m_NodeRow = nr;
			if (nr >= 0 && nr < m_Nodes.Count() && m_Nodes[nr].Id != m_NodeSelId)
				SelectNode(m_Nodes[nr].Id);
		}
		int ar = m_AnsList.GetSelectedRow();
		if (ar != m_AnsRow)
		{
			m_AnsRow = ar;
			QuestNode node = FindNode(m_NodeSelId);
			if (node && ar >= 0 && ar < node.Answers.Count())
			{
				QuestAnswer a = node.Answers[ar];
				SetEdit(m_EdAnswer, a.Text);
				m_AnsNext = a.Next;
				m_AnsQuest = a.QuestId;
				UpdateAnswerButtons();
			}
		}
	}

	// ================================================================= quests tab

	protected void BuildQuestTab()
	{
		int T = TAB_QUEST;
		m_QuestHeader = MkLabel(T, "Задания", 0.0, 0.065, 0.28, 0.04);
		m_QuestList = MkList(T, "ListQuests", 0.0, 0.11, 0.28, 0.72);
		m_BtnNewQuest = MkButton(T, "Новое задание", 0.0, 0.85, 0.28, 0.05);
		m_BtnQuestRefresh = MkButton(T, "Обновить", 0.0, 0.91, 0.28, 0.05);

		float lx = 0.3;
		float lw = 0.135;
		float ix = 0.44;
		float iw = 0.2;
		float h = 0.044;
		float th = 0.1;
		MkLabel(T, "Название", lx, 0.065, lw, h);
		m_EdTitle = MkLongEdit(T, ix, 0.065, iw, h);
		MkLabel(T, "Квестовик", lx, 0.115, lw, h);
		m_BtnQuestNpc = MkButton(T, "", ix, 0.115, iw, h);
		MkLabel(T, "Открывается после", lx, 0.165, lw, h);
		m_BtnRequires = MkButton(T, "", ix, 0.165, iw, h);
		MkLabel(T, "Повторяемое", lx, 0.215, lw, h);
		m_BtnRepeat = MkButton(T, "", ix, 0.215, iw, h);
		MkLabel(T, "Игрок спрашивает", lx, 0.265, lw, h);
		m_EdAsk = MkLongEdit(T, ix, 0.265, iw, h);
		MkLabel(T, "Квестовик предлагает", lx, 0.315, lw, h);
		m_EdOffer = MkLongEdit(T, ix, 0.315, iw, th);
		MkLabel(T, "Когда игрок взял", lx, 0.425, lw, h);
		m_EdAccept = MkLongEdit(T, ix, 0.425, iw, th);
		MkLabel(T, "Если ещё не готово", lx, 0.535, lw, h);
		m_EdProgress = MkLongEdit(T, ix, 0.535, iw, th);
		MkLabel(T, "При сдаче", lx, 0.645, lw, h);
		m_EdDone = MkLongEdit(T, ix, 0.645, iw, th);
		m_BtnQuestSave = MkButton(T, "Сохранить", lx, 0.765, 0.168, 0.05);
		m_BtnQuestDelete = MkButton(T, "Удалить задание", lx + 0.172, 0.765, 0.168, 0.05);
		MkText(T, "Колесо мыши над полем листает длинный текст. «Открывается после» — цепочки. Задание без условий игрокам не показывается. «Игрок спрашивает» — для заданий, не привязанных к ответу в разговоре.", lx, 0.83, 0.34, 0.14);

		float rx = 0.655;
		float rw = 0.345;
		float hw = 0.17;
		m_BtnModeObj = MkButton(T, "", rx, 0.065, hw, h);
		m_BtnModeRew = MkButton(T, "", rx + hw + 0.005, 0.065, hw, h);
		m_QuestLinesList = MkList(T, "ListQuestLines", rx, 0.125, rw, 0.38);
		m_EdQuestLine = MkLongEdit(T, rx, 0.515, rw, 0.055);
		float tw = 0.111;
		m_BtnQLineAdd = MkButton(T, "Добавить", rx, 0.578, tw, h);
		m_BtnQLineSet = MkButton(T, "Заменить", rx + tw + 0.006, 0.578, tw, h);
		m_BtnQLineDel = MkButton(T, "Удалить", rx + 2 * (tw + 0.006), 0.578, tw, h);
		m_BtnPointHere = MkButton(T, "Точка: где я стою", rx, 0.636, hw, h);
		m_BtnItemInHands = MkButton(T, "Предмет в руках", rx + hw + 0.005, 0.636, hw, h);
		m_QuestHelp = MkText(T, "", rx, 0.7, rw, 0.27);
	}

	protected QuestDef SelectedQuest()
	{
		foreach (QuestDef q : QuestClient.s_AdminQuests)
		{
			if (q.Id == m_QuestSelId)
				return q;
		}
		return null;
	}

	protected QuestDef QuestById(int id)
	{
		foreach (QuestDef q : QuestClient.s_AdminQuests)
		{
			if (q.Id == id)
				return q;
		}
		return null;
	}

	protected void FillQuestList()
	{
		if (!m_QuestList)
			return;
		m_QuestList.ClearItems();
		m_QuestRowIds.Clear();
		int sel = -1;
		for (int i = 0; i < QuestClient.s_AdminQuests.Count(); i++)
		{
			QuestDef q = QuestClient.s_AdminQuests[i];
			if (m_NpcSelId > 0 && q.NpcId != m_NpcSelId)
				continue;
			string title = q.Title;
			if (title == "")
				title = "(пустое — нажмите и заполните)";
			string row = "#" + q.Id + "  " + title;
			QuestNpc n = NpcById(q.NpcId);
			if (m_NpcSelId == 0 && n)
				row += "  — " + n.Name;
			m_QuestList.AddItem(row, null, 0);
			m_QuestRowIds.Insert(q.Id);
			if (q.Id == m_QuestSelId)
				sel = m_QuestRowIds.Count() - 1;
		}
		if (sel >= 0)
			m_QuestList.SelectRow(sel);
		m_QuestRow = m_QuestList.GetSelectedRow();
	}

	protected void UpdateQuestButtons()
	{
		QuestNpc n = NpcById(m_QuestNpcId);
		if (n)
			SetText(m_BtnQuestNpc, "#" + n.Id + " " + n.Name);
		else
			SetText(m_BtnQuestNpc, "не выбран (нажмите)");
		QuestDef req = QuestById(m_Requires);
		if (req)
			SetText(m_BtnRequires, "#" + req.Id + " " + req.Title);
		else
			SetText(m_BtnRequires, "сразу");
		if (m_Repeat)
			SetText(m_BtnRepeat, "да");
		else
			SetText(m_BtnRepeat, "нет");
	}

	protected void ClearQuestFields()
	{
		m_QuestSelId = 0;
		m_QuestNpcId = m_NpcSelId;
		if (m_QuestNpcId == 0 && QuestClient.s_AdminNpcs.Count() > 0)
			m_QuestNpcId = QuestClient.s_AdminNpcs[0].Id;
		m_Requires = 0;
		m_Repeat = false;
		m_QuestDraft = null;
		FillQuestEdits(null);
		m_Objectives.Clear();
		m_Rewards.Clear();
		UpdateQuestButtons();
		FillQuestLines();
	}

	// the text fields of the quest tab (null = empty)
	protected void FillQuestEdits(QuestDef q)
	{
		if (!q)
		{
			SetEdit(m_EdTitle, "");
			SetEdit(m_EdAsk, "");
			SetEdit(m_EdOffer, "");
			SetEdit(m_EdAccept, "");
			SetEdit(m_EdProgress, "");
			SetEdit(m_EdDone, "");
			return;
		}
		SetEdit(m_EdTitle, q.Title);
		SetEdit(m_EdAsk, q.Ask);
		SetEdit(m_EdOffer, q.Offer);
		SetEdit(m_EdAccept, q.Accept);
		SetEdit(m_EdProgress, q.Progress);
		SetEdit(m_EdDone, q.Done);
	}

	protected void LoadQuestFields(QuestDef q)
	{
		if (!q)
		{
			ClearQuestFields();
			return;
		}
		m_QuestSelId = q.Id;
		m_QuestNpcId = q.NpcId;
		m_Requires = q.Requires;
		m_Repeat = q.Repeatable;
		m_QuestDraft = null;
		FillQuestEdits(q);
		m_Objectives.Clear();
		foreach (string ol : q.Objectives)
			m_Objectives.Insert(ol);
		m_Rewards.Clear();
		foreach (string rl : q.Rewards)
			m_Rewards.Insert(rl);
		UpdateQuestButtons();
		FillQuestLines();
	}

	protected array<string> QuestLines()
	{
		if (m_LinesMode == 1)
			return m_Rewards;
		return m_Objectives;
	}

	protected void SetLinesMode(int mode)
	{
		m_LinesMode = mode;
		if (mode == 0)
		{
			SetText(m_BtnModeObj, "> Условия <");
			SetText(m_BtnModeRew, "Награды");
			if (m_QuestHelp)
				m_QuestHelp.SetText("Условия, по строке на каждое:\nitem КЛАСС 15 take — 15 шт. в инвентаре или руках (take = заберут при сдаче)\nvisit X Y Z 50 Название — прийти в точку (радиус 50 м; X Y Z как в VPP)\nkill ZombieBase 10 — убить (AnimalBase — животные, SurvivorBase — люди, или класс)\ntalk 3 — поговорить с квестовиком #3");
		}
		else
		{
			SetText(m_BtnModeObj, "Условия");
			SetText(m_BtnModeRew, "> Награды <");
			if (m_QuestHelp)
				m_QuestHelp.SetText("Награды, по строке на каждую:\nitem КЛАСС 2 — предмет (патроны и стаки: число = количество)\ninfo текст — информация: игрок увидит её при сдаче и в КПК (например, координаты тайника)\n\nКлассы — любые, из любых модов.");
		}
		FillQuestLines();
	}

	protected void FillQuestLines()
	{
		if (!m_QuestLinesList)
			return;
		m_QuestLinesList.ClearItems();
		array<string> lines = QuestLines();
		foreach (string line : lines)
			m_QuestLinesList.AddItem(line, null, 0);
		m_QuestLineRow = -1;
	}

	protected QuestDef QuestFromFields()
	{
		QuestDef q = new QuestDef();
		q.Id = m_QuestSelId;
		q.NpcId = m_QuestNpcId;
		q.Title = Val(m_EdTitle);
		q.Ask = Val(m_EdAsk);
		q.Offer = Val(m_EdOffer);
		q.Accept = Val(m_EdAccept);
		q.Progress = Val(m_EdProgress);
		q.Done = Val(m_EdDone);
		q.Requires = m_Requires;
		q.Repeatable = m_Repeat;
		foreach (string ol : m_Objectives)
			q.Objectives.Insert(ol);
		foreach (string rl : m_Rewards)
			q.Rewards.Insert(rl);
		return q;
	}

	// the next quest giver / quest in the list (a button cycles through them)
	protected int NextNpcId(int current)
	{
		array<ref QuestNpc> list = QuestClient.s_AdminNpcs;
		if (list.Count() == 0)
			return 0;
		for (int i = 0; i < list.Count(); i++)
		{
			if (list[i].Id == current)
				return list[(i + 1) % list.Count()].Id;
		}
		return list[0].Id;
	}

	protected int NextRequires(int current)
	{
		array<ref QuestDef> list = QuestClient.s_AdminQuests;
		// 0 (none) -> first quest -> ... -> last -> 0, skipping the quest itself
		int start = -1;
		for (int i = 0; i < list.Count(); i++)
		{
			if (list[i].Id == current)
				start = i;
		}
		for (int k = start + 1; k < list.Count(); k++)
		{
			if (list[k].Id != m_QuestSelId)
				return list[k].Id;
		}
		return 0;
	}

	// ================================================================= update / input

	override void ShowSubMenu()
	{
		super.ShowSubMenu();
		if (m_Init)
			QuestClient.AdminRequest();
	}


	// ---- moving the window by its header (own dragging: the engine's drag left a ghost of the header)
	protected bool m_WinDrag;
	protected bool m_WinMouseWas;
	protected int m_WinDragX;
	protected int m_WinDragY;
	protected float m_WinStartX;
	protected float m_WinStartY;

	protected void UpdateWindowDrag()
	{
		if (!M_SUB_WIDGET || !m_TitlePanel)
			return;
		bool down = (GetMouseState(MouseState.LEFT) & MB_PRESSED_MASK) != 0;
		int mx;
		int my;
		GetMousePos(mx, my);
		if (down && !m_WinMouseWas)
		{
			float hx;
			float hy;
			float hw;
			float hh;
			m_TitlePanel.GetScreenPos(hx, hy);
			m_TitlePanel.GetScreenSize(hw, hh);
			// the close button at the right end is not a handle
			if (mx >= hx && mx <= hx + hw - 40 && my >= hy && my <= hy + hh)
			{
				m_WinDrag = true;
				m_WinDragX = mx;
				m_WinDragY = my;
				M_SUB_WIDGET.GetPos(m_WinStartX, m_WinStartY);
			}
		}
		if (!down)
			m_WinDrag = false;
		if (m_WinDrag)
			M_SUB_WIDGET.SetPos(m_WinStartX + mx - m_WinDragX, m_WinStartY + my - m_WinDragY);
		m_WinMouseWas = down;
	}

	override void OnUpdate(float timeslice)
	{
		super.OnUpdate(timeslice);
		if (!m_Init)
			return;
		bool winShown = IsSubMenuVisible();
		// a hidden window gives its widgets back (other mods' windows need them), an opened one builds its tab again
		if (!winShown)
		{
			if (m_WinWasShown && m_Built >= 0)
			{
				LeaveTab(m_Built);
				DestroyTab(m_Built);
				m_Built = -1;
			}
			m_WinWasShown = false;
			return;
		}
		if (!m_WinWasShown)
		{
			m_WinWasShown = true;
			if (m_Built != m_Tab)
				ShowTab(m_Tab);
		}
		UpdateWindowDrag();
		foreach (QuestTextBox box : m_Boxes)
			box.Sync();
		UpdateDrag();

		if (m_DataVer != QuestClient.s_AdminVersion)
		{
			m_DataVer = QuestClient.s_AdminVersion;
			if (m_PickNewNpc)
			{
				m_PickNewNpc = false;
				foreach (QuestNpc newest : QuestClient.s_AdminNpcs)
				{
					if (newest.Id > m_NpcSelId)
						m_NpcSelId = newest.Id;
				}
			}
			if (m_PickNewQuest)
			{
				m_PickNewQuest = false;
				foreach (QuestDef newestQ : QuestClient.s_AdminQuests)
				{
					if (newestQ.Id > m_QuestSelId)
						m_QuestSelId = newestQ.Id;
				}
			}
			FillNpcList();
			FillQuestList();
			// a new one got its id from the server: select the newest
			if (m_NpcSelId == 0 && m_NpcRow < 0)
				ClearNpcFields();
			else
				LoadNpcFields(SelectedNpc());
			if (m_QuestSelId > 0)
				LoadQuestFields(SelectedQuest());
			else
				UpdateQuestButtons();
		}
		if (m_MsgVer != QuestClient.s_AdminMsgVersion)
		{
			m_MsgVer = QuestClient.s_AdminMsgVersion;
			Say(QuestClient.s_AdminMsg);
		}

		int nr = m_NpcList.GetSelectedRow();
		if (nr != m_NpcRow)
		{
			m_NpcRow = nr;
			m_NpcDelArm = false;
			SetText(m_BtnNpcDelete, "Удалить квестовика");
			if (nr >= 0 && nr < QuestClient.s_AdminNpcs.Count())
			{
				m_NodeSelId = 0;
				LoadNpcFields(QuestClient.s_AdminNpcs[nr]);
				// another quest giver: his quests
				ClearQuestFields();
				m_QuestRow = -1;
				FillQuestList();
			}
		}
		UpdateTalkSelection();
		int qr = m_QuestList.GetSelectedRow();
		if (qr != m_QuestRow)
		{
			m_QuestRow = qr;
			m_QuestDelArm = false;
			SetText(m_BtnQuestDelete, "Удалить задание");
			if (qr >= 0 && qr < m_QuestRowIds.Count())
				LoadQuestFields(QuestById(m_QuestRowIds[qr]));
		}
		int ql = m_QuestLinesList.GetSelectedRow();
		if (ql != m_QuestLineRow)
		{
			m_QuestLineRow = ql;
			array<string> lines = QuestLines();
			if (ql >= 0 && ql < lines.Count())
				SetEdit(m_EdQuestLine, lines[ql]);
		}
	}

	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (super.OnClick(w, x, y, button))
			return true;
		if (!m_Init)
			return false;

		if (w == m_BtnTabNpc)
		{
			ShowTab(TAB_NPC);
			return true;
		}
		if (w == m_BtnTabQuest)
		{
			ShowTab(TAB_QUEST);
			return true;
		}
		if (w == m_BtnTabTalk)
		{
			ShowTab(TAB_TALK);
			return true;
		}
		if (TalkClick(w))
			return true;
		if (w == m_BtnNpcRefresh || w == m_BtnQuestRefresh)
		{
			QuestClient.AdminRequest();
			return true;
		}

		// ---- quest givers
		if (w == m_BtnNewSurvivor || w == m_BtnNewArea)
		{
			QuestNpc created = new QuestNpc();
			created.Id = 0;
			if (w == m_BtnNewArea)
			{
				created.Kind = QuestNpcKind.AREA;
				created.Name = "Зона разговора";
				created.Radius = 5;
			}
			created.Yaw = MyYaw();   // he looks where the admin looks
			m_NpcSelId = 0;
			m_NpcRow = -1;
			m_PickNewNpc = true;
			QuestClient.AdminSaveNpc(created, true);
			Say("Создаю...");
			return true;
		}
		if (w == m_BtnNpcKind)
		{
			if (m_NpcKind == QuestNpcKind.SURVIVOR)
				m_NpcKind = QuestNpcKind.AREA;
			else
				m_NpcKind = QuestNpcKind.SURVIVOR;
			SetText(m_BtnNpcKind, KindText(m_NpcKind));
			return true;
		}
		if (w == m_BtnYawMine)
		{
			SetEdit(m_EdNpcYaw, Math.Round(MyYaw()).ToString());
			return true;
		}
		if (w == m_BtnYawFace)
		{
			QuestNpc faced = SelectedNpc();
			PlayerBase me = PlayerBase.Cast(GetGame().GetPlayer());
			if (faced && me)
			{
				vector dir = me.GetPosition() - faced.Pos;
				dir[1] = 0;
				vector ang = dir.VectorToAngles();
				SetEdit(m_EdNpcYaw, Math.Round(ang[0]).ToString());
			}
			return true;
		}
		if (w == m_BtnNpcSave || w == m_BtnNpcMove)
		{
			if (m_NpcSelId == 0 && w == m_BtnNpcSave)
			{
				Say("Выберите квестовика в списке или создайте нового");
				return true;
			}
			QuestClient.AdminSaveNpc(NpcFromFields(), w == m_BtnNpcMove);
			Say("Сохраняю...");
			return true;
		}
		if (w == m_BtnNpcDelete)
		{
			if (m_NpcSelId == 0)
				return true;
			if (!m_NpcDelArm)
			{
				m_NpcDelArm = true;
				SetText(m_BtnNpcDelete, "ТОЧНО удалить?");
				return true;
			}
			m_NpcDelArm = false;
			SetText(m_BtnNpcDelete, "Удалить квестовика");
			QuestClient.AdminDeleteNpc(m_NpcSelId);
			ClearNpcFields();
			m_NpcRow = -1;
			return true;
		}
		// ---- quests
		if (w == m_BtnNewQuest)
		{
			// an empty quest appears in the list at once (selected): fill in the fields and press «Сохранить»
			if (m_NpcSelId == 0)
			{
				Say("Сначала выберите квестовика на вкладке «Квестовики»");
				return true;
			}
			ClearQuestFields();
			QuestDef blank = QuestFromFields();
			blank.NpcId = m_NpcSelId;
			blank.Id = 0;
			m_QuestSelId = 0;
			m_QuestRow = -1;
			m_PickNewQuest = true;
			QuestClient.AdminSaveQuest(blank);
			Say("Создаю пустое задание...");
			return true;
		}
		if (w == m_BtnQuestNpc)
		{
			m_QuestNpcId = NextNpcId(m_QuestNpcId);
			UpdateQuestButtons();
			return true;
		}
		if (w == m_BtnRequires)
		{
			m_Requires = NextRequires(m_Requires);
			UpdateQuestButtons();
			return true;
		}
		if (w == m_BtnRepeat)
		{
			m_Repeat = !m_Repeat;
			UpdateQuestButtons();
			return true;
		}
		if (w == m_BtnModeObj)
		{
			SetLinesMode(0);
			return true;
		}
		if (w == m_BtnModeRew)
		{
			SetLinesMode(1);
			return true;
		}
		if (w == m_BtnQuestSave)
		{
			// a line typed but not added with «Добавить»: added now
			string pending = Val(m_EdQuestLine);
			if (pending != "")
			{
				bool pendingOk;
				if (m_LinesMode == 1)
					pendingOk = QuestReward.Parse(pending) != null;
				else
					pendingOk = QuestObjective.Parse(pending) != null;
				array<string> pendingTo = QuestLines();
				if (pendingOk && pendingTo.Find(pending) < 0)
				{
					pendingTo.Insert(pending);
					FillQuestLines();
					SetEdit(m_EdQuestLine, "");
				}
			}
			QuestDef saved = QuestFromFields();
			if (saved.Id == 0)
				m_PickNewQuest = true;
			QuestClient.AdminSaveQuest(saved);
			if (m_QuestNpcId == 0)
				Say("Сохраняю... Квестовик не выбран: задание никому не назначено");
			else if (saved.Objectives.Count() == 0)
				Say("Сохраняю... НЕТ УСЛОВИЙ — задание не будет предлагаться (добавьте условие кнопкой «Добавить»)");
			else
				Say("Сохраняю...");
			return true;
		}
		if (w == m_BtnQuestDelete)
		{
			if (m_QuestSelId == 0)
				return true;
			if (!m_QuestDelArm)
			{
				m_QuestDelArm = true;
				SetText(m_BtnQuestDelete, "ТОЧНО удалить?");
				return true;
			}
			m_QuestDelArm = false;
			SetText(m_BtnQuestDelete, "Удалить задание");
			QuestClient.AdminDeleteQuest(m_QuestSelId);
			ClearQuestFields();
			m_QuestRow = -1;
			return true;
		}
		if (w == m_BtnQLineAdd || w == m_BtnQLineSet)
		{
			string qline = Val(m_EdQuestLine);
			if (qline == "")
				return true;
			bool ok;
			if (m_LinesMode == 1)
				ok = QuestReward.Parse(qline) != null;
			else
				ok = QuestObjective.Parse(qline) != null;
			if (!ok)
			{
				Say("Строка не по формату, см. подсказку справа внизу");
				return true;
			}
			array<string> target = QuestLines();
			if (w == m_BtnQLineSet && m_QuestLineRow >= 0 && m_QuestLineRow < target.Count())
				target.Set(m_QuestLineRow, qline);
			else
				target.Insert(qline);
			FillQuestLines();
			SetEdit(m_EdQuestLine, "");
			Say("Строка изменена: не забудьте «Сохранить»");
			return true;
		}
		if (w == m_BtnQLineDel)
		{
			array<string> from = QuestLines();
			if (m_QuestLineRow >= 0 && m_QuestLineRow < from.Count())
			{
				from.Remove(m_QuestLineRow);
				FillQuestLines();
				Say("Строка удалена: не забудьте «Сохранить»");
			}
			return true;
		}
		if (w == m_BtnPointHere)
		{
			PlayerBase here = PlayerBase.Cast(GetGame().GetPlayer());
			if (here)
			{
				vector p = here.GetPosition();
				SetEdit(m_EdQuestLine, "visit " + Math.Round(p[0]) + " " + Math.Round(p[1]) + " " + Math.Round(p[2]) + " 30 Место");
				if (m_LinesMode != 0)
					SetLinesMode(0);
			}
			return true;
		}
		if (w == m_BtnItemInHands)
		{
			PlayerBase holder = PlayerBase.Cast(GetGame().GetPlayer());
			EntityAI inHands = null;
			if (holder)
				inHands = holder.GetHumanInventory().GetEntityInHands();
			if (!inHands)
			{
				Say("Возьмите предмет в руки");
				return true;
			}
			if (m_LinesMode == 1)
				SetEdit(m_EdQuestLine, "item " + inHands.GetType() + " 1");
			else
				SetEdit(m_EdQuestLine, "item " + inHands.GetType() + " 1 take");
			return true;
		}
		return false;
	}
};

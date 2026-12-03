// The words of the quest giver: a panel in the middle, the answers listed under the text. The answers are picked
// here: mouse wheel (the inputs of the action menu) and F; the vanilla action list is hidden meanwhile.
// The text is typed letter by letter and the panel grows with it. Turned away: hidden (the answers too);
// further than the talk radius + 0.5 m: the dialog closes ("Talk" starts it again).
class QuestDialogHud
{
	protected static const float CHARS_PER_SEC = 55;
	protected static const int CHARS_PER_LINE = 66;    // ~560 px of text at size 15
	protected static const int LINE_PX = 20;
	protected static const int WIDTH = 620;
	protected static const int MIN_H = 96;
	protected static const int MAX_H = 480;
	protected static const float FACE_DEG = 70;         // turned further away than this: hidden

	protected Widget m_Root;
	protected TextWidget m_Name;
	protected MultilineTextWidget m_Text;
	protected TextWidget m_Hint;
	protected MultilineTextWidget m_Answers;
	protected string m_AnswersShown = "-";
	protected int m_Sel;                  // the marked answer
	protected int m_Version = -1;
	protected float m_Typed;              // letters shown
	protected int m_TotalLetters;
	protected int m_LastShown = -1;
	protected PlayerBase m_Body;          // the quest giver's character (null: an area)
	protected vector m_AreaPos;
	protected float m_Radius = 3;

	void QuestDialogHud()
	{
		m_Root = GetGame().GetWorkspace().CreateWidgets("Quest/gui/layouts/quest_dialog.layout");
		if (!m_Root)
		{
			Print("[Quest] !!! quest_dialog.layout not created");
			return;
		}
		m_Name = TextWidget.Cast(m_Root.FindAnyWidget("Name"));
		m_Text = MultilineTextWidget.Cast(m_Root.FindAnyWidget("Text"));
		m_Hint = TextWidget.Cast(m_Root.FindAnyWidget("Hint"));
		m_Answers = MultilineTextWidget.Cast(m_Root.FindAnyWidget("Answers"));
		if (m_Hint)
			m_Hint.SetText("Колесо мыши: выбрать ответ, F: ответить");
		m_Root.Show(false);
	}

	void ~QuestDialogHud()
	{
		if (m_Root)
			m_Root.Unlink();
	}

	// who we talk to: the character nearby with this id, else an area quest giver
	protected void FindPartner(PlayerBase player)
	{
		m_Body = null;
		m_Radius = 3;
		foreach (QuestClientNpc n : QuestClient.s_Npcs)
		{
			if (n.Id == QuestClient.s_NpcId)
			{
				m_AreaPos = n.Pos;
				m_Radius = n.Radius;
			}
		}
		array<Object> objects = new array<Object>();
		GetGame().GetObjectsAtPosition(player.GetPosition(), 10, objects, null);
		foreach (Object obj : objects)
		{
			PlayerBase body = PlayerBase.Cast(obj);
			if (body && body != player && body.Quest_GetNpcId() == QuestClient.s_NpcId)
			{
				m_Body = body;
				m_Radius = Math.Max(m_Radius, 2.5);
				return;
			}
		}
	}

	// false: walked away (the dialog closes); facing tells if he looks at the quest giver
	protected bool InRange(PlayerBase player, out bool facing)
	{
		facing = true;
		vector me = player.GetPosition();
		vector at = m_AreaPos;
		if (m_Body)
			at = m_Body.GetPosition();
		float dx = at[0] - me[0];
		float dz = at[2] - me[2];
		float dist = Math.Sqrt(dx * dx + dz * dz);
		if (dist > m_Radius + 0.5)
			return false;
		if (m_Body && dist > 0.3)
		{
			vector look = GetGame().GetCurrentCameraDirection();
			look[1] = 0;
			look.Normalize();
			vector to = Vector(dx, 0, dz);
			to.Normalize();
			float cosA = look[0] * to[0] + look[2] * to[2];
			facing = cosA >= Math.Cos(FACE_DEG * Math.DEG2RAD);
		}
		return true;
	}

	protected int Lines(string text)
	{
		array<string> paragraphs = new array<string>();
		text.Split("\n", paragraphs);
		int lines = 0;
		foreach (string p : paragraphs)
		{
			int len = p.LengthUtf8();
			int n = (len + CHARS_PER_LINE - 1) / CHARS_PER_LINE;
			lines += Math.Max(1, n);
		}
		return Math.Max(1, lines);
	}

	void Update(float timeslice)
	{
		if (!m_Root)
			return;
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (QuestClient.s_Open && (!player || !player.IsAlive()))
			QuestClient.Close();

		if (m_Version != QuestClient.s_Version)
		{
			m_Version = QuestClient.s_Version;
			m_Typed = 0;
			m_LastShown = -1;
			m_TotalLetters = QuestClient.s_Text.LengthUtf8();
			m_Sel = 0;
			if (m_Name)
				m_Name.SetText(QuestClient.s_Name);
			if (QuestClient.s_Open && player)
				FindPartner(player);
		}

		bool facing = true;
		if (QuestClient.s_Open && player && !InRange(player, facing))
			QuestClient.Close();

		// hidden under menus (inventory, map, admin panel) and when turned away
		bool show = QuestClient.s_Open && facing && !GetGame().GetUIManager().GetMenu();
		QuestClient.s_Visible = show;
		m_Root.Show(show);
		if (!QuestClient.s_Open)
			return;

		// typing
		if (m_Typed < m_TotalLetters)
			m_Typed = Math.Min(m_TotalLetters, m_Typed + CHARS_PER_SEC * timeslice);
		int shown = m_Typed;
		string answers = "";
		if (shown >= m_TotalLetters)
		{
			HandleInput();
			answers = AnswersText(player);
		}
		if (shown == m_LastShown && answers == m_AnswersShown)
			return;
		m_LastShown = shown;
		m_AnswersShown = answers;

		string part = QuestClient.s_Text.SubstringUtf8(0, shown);
		int textH = Lines(part) * LINE_PX + 4;
		int answersH = 0;
		if (answers != "")
			answersH = QuestClient.s_Answers.Count() * LINE_PX + 10;
		int height = Math.Clamp(42 + textH + answersH + 30, MIN_H, MAX_H);
		m_Root.SetSize(WIDTH, height);
		if (m_Text)
		{
			m_Text.SetSize(WIDTH - 40, textH);
			m_Text.SetText(part);
		}
		if (m_Answers)
		{
			m_Answers.SetPos(20, 42 + textH + 6);
			m_Answers.SetSize(WIDTH - 40, Math.Max(answersH, 4));
			m_Answers.SetText(answers);
		}
	}

	// wheel moves the mark, F answers (the vanilla actions of the quest giver are gone, see CCTMan in 4_World)
	protected void HandleInput()
	{
		int count = QuestClient.s_Answers.Count();
		if (count == 0)
			return;
		UAInput next = GetUApi().GetInputByID(UANextAction);
		UAInput prev = GetUApi().GetInputByID(UAPrevAction);
		UAInput use = GetUApi().GetInputByName("UAAction");
		if (next && next.LocalPress())
			m_Sel = (m_Sel + 1) % count;
		if (prev && prev.LocalPress())
			m_Sel = (m_Sel + count - 1) % count;
		if (m_Sel >= count)
			m_Sel = 0;
		if (use && use.LocalPress())
			QuestClient.SendAnswer(m_Sel);
	}

	protected string AnswersText(PlayerBase player)
	{
		string text = "";
		for (int i = 0; i < QuestClient.s_Answers.Count(); i++)
		{
			if (i > 0)
				text += "\n";
			if (i == m_Sel)
				text += "»  " + QuestClient.s_Answers[i];
			else
				text += "     " + QuestClient.s_Answers[i];
		}
		return text;
	}
};

// the vanilla action list near the crosshair is hidden while the dialog panel shows the answers
modded class ItemActionsWidget
{
	override protected void Update()
	{
		if (QuestClient.s_Open && QuestClient.s_Visible)
		{
			if (m_Root)
				m_Root.Show(false);
			return;
		}
		super.Update();
	}
};

modded class MissionGameplay
{
	protected ref QuestDialogHud m_QuestHud;

	override void OnUpdate(float timeslice)
	{
		super.OnUpdate(timeslice);
		if (!m_QuestHud)
		{
			Print("[Quest] client part loaded");
			m_QuestHud = new QuestDialogHud();
		}
		m_QuestHud.Update(timeslice);
	}
};

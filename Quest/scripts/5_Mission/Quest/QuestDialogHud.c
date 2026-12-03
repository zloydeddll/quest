// The words of the quest giver: a panel left of the action menu (the answers are the actions of the menu).
// The text is typed letter by letter and the panel grows with it. Turned away: hidden (the answers too);
// further than the talk radius + 0.5 m: the dialog closes ("Talk" starts it again).
class QuestDialogHud
{
	protected static const float CHARS_PER_SEC = 55;
	protected static const int CHARS_PER_LINE = 66;    // ~560 px of text at size 15
	protected static const int LINE_PX = 20;
	protected static const int WIDTH = 600;
	protected static const int MIN_H = 96;
	protected static const int MAX_H = 400;
	protected static const float FACE_DEG = 70;         // turned further away than this: hidden

	protected Widget m_Root;
	protected TextWidget m_Name;
	protected MultilineTextWidget m_Text;
	protected TextWidget m_Hint;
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
		if (m_Hint)
			m_Hint.SetText("Ответ: колесо мыши, выбрать: F");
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
		if (shown == m_LastShown)
			return;
		m_LastShown = shown;
		string part = QuestClient.s_Text.SubstringUtf8(0, shown);
		int textH = Lines(part) * LINE_PX + 4;
		int height = Math.Clamp(42 + textH + 30, MIN_H, MAX_H);
		m_Root.SetSize(WIDTH, height);
		if (m_Text)
		{
			m_Text.SetSize(WIDTH - 40, height - 72);
			m_Text.SetText(part);
		}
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

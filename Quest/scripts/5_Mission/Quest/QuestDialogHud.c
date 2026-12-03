// The words of the quest giver: a panel above the action menu. The answers are the actions of the menu.
class QuestDialogHud
{
	protected Widget m_Root;
	protected TextWidget m_Name;
	protected MultilineTextWidget m_Text;
	protected TextWidget m_Hint;
	protected int m_Version = -1;

	void QuestDialogHud()
	{
		m_Root = GetGame().GetWorkspace().CreateWidgets("Quest/gui/layouts/quest_dialog.layout");
		if (!m_Root)
		{
			Print("[Quest] !!! quest_dialog.layout not found");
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

	void Update()
	{
		if (!m_Root)
			return;
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (QuestClient.s_Open && (!player || !player.IsAlive()))
			QuestClient.Close();
		// hidden under menus (inventory, map, admin panel): the action menu is not there either
		bool show = QuestClient.s_Open && !GetGame().GetUIManager().GetMenu();
		m_Root.Show(show);
		if (m_Version == QuestClient.s_Version)
			return;
		m_Version = QuestClient.s_Version;
		if (m_Name)
			m_Name.SetText(QuestClient.s_Name);
		if (m_Text)
			m_Text.SetText(QuestClient.s_Text);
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
		m_QuestHud.Update();
	}
};

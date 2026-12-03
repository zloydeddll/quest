// «Talk» and the answers of a dialog: ordinary actions of the action menu (mouse wheel, F).
// Both are actions of the player himself (no item, any target): a quest giver can also be just an area.

class ActionQuestTalk : ActionInteractBase
{
	void ActionQuestTalk()
	{
		m_CommandUID = DayZPlayerConstants.CMD_ACTIONMOD_INTERACTONCE;
		m_StanceMask = DayZPlayerConstants.STANCEMASK_ERECT | DayZPlayerConstants.STANCEMASK_CROUCH;
		m_Text = "Поговорить";
	}

	override void CreateConditionComponents()
	{
		m_ConditionItem = new CCINone();
		m_ConditionTarget = new CCTNone();
	}

	override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
	{
		if (GetGame().IsDedicatedServer())
		{
			QuestServer server = QuestServer.Get();
			Object obj = null;
			if (target)
				obj = target.GetObject();
			return server && server.FindTalkNpc(player, obj) != null;
		}
		return QuestClient.CanTalk(player, target);
	}

	override void OnExecuteServer(ActionData action_data)
	{
		super.OnExecuteServer(action_data);
		Object obj = null;
		if (action_data.m_Target)
			obj = action_data.m_Target.GetObject();
		if (QuestServer.Get())
			QuestServer.Get().StartTalk(action_data.m_Player, obj);
	}
};

class ActionQuestAnswer : ActionInteractBase
{
	protected int m_Index;

	void ActionQuestAnswer()
	{
		m_CommandUID = DayZPlayerConstants.CMD_ACTIONMOD_INTERACTONCE;
		m_StanceMask = DayZPlayerConstants.STANCEMASK_ERECT | DayZPlayerConstants.STANCEMASK_CROUCH;
		m_Text = "...";
	}

	override void CreateConditionComponents()
	{
		m_ConditionItem = new CCINone();
		m_ConditionTarget = new CCTNone();
	}

	int GetIndex()
	{
		return m_Index;
	}

	override string GetText()
	{
		string text = QuestClient.AnswerText(m_Index);
		if (text == "")
			return m_Text;
		return text;
	}

	override bool ActionCondition(PlayerBase player, ActionTarget target, ItemBase item)
	{
		if (GetGame().IsDedicatedServer())
			return QuestServer.Get() && QuestServer.Get().HasAnswer(player, m_Index);
		return QuestClient.HasAnswer(m_Index);
	}

	override void OnExecuteServer(ActionData action_data)
	{
		super.OnExecuteServer(action_data);
		if (QuestServer.Get())
			QuestServer.Get().OnAnswer(action_data.m_Player, m_Index);
	}
};

class ActionQuestAnswer0 : ActionQuestAnswer
{
	void ActionQuestAnswer0() { m_Index = 0; }
};
class ActionQuestAnswer1 : ActionQuestAnswer
{
	void ActionQuestAnswer1() { m_Index = 1; }
};
class ActionQuestAnswer2 : ActionQuestAnswer
{
	void ActionQuestAnswer2() { m_Index = 2; }
};
class ActionQuestAnswer3 : ActionQuestAnswer
{
	void ActionQuestAnswer3() { m_Index = 3; }
};
class ActionQuestAnswer4 : ActionQuestAnswer
{
	void ActionQuestAnswer4() { m_Index = 4; }
};
class ActionQuestAnswer5 : ActionQuestAnswer
{
	void ActionQuestAnswer5() { m_Index = 5; }
};
class ActionQuestAnswer6 : ActionQuestAnswer
{
	void ActionQuestAnswer6() { m_Index = 6; }
};
class ActionQuestAnswer7 : ActionQuestAnswer
{
	void ActionQuestAnswer7() { m_Index = 7; }
};

modded class ActionConstructor
{
	override void RegisterActions(TTypenameArray actions)
	{
		super.RegisterActions(actions);
		actions.Insert(ActionQuestTalk);
		actions.Insert(ActionQuestAnswer0);
		actions.Insert(ActionQuestAnswer1);
		actions.Insert(ActionQuestAnswer2);
		actions.Insert(ActionQuestAnswer3);
		actions.Insert(ActionQuestAnswer4);
		actions.Insert(ActionQuestAnswer5);
		actions.Insert(ActionQuestAnswer6);
		actions.Insert(ActionQuestAnswer7);
	}
};

// VPPAdminTools permissions: Quest:Admin (the commands of the window) and MenuQuestAdmin (the button)
modded class ChatCommandManager
{
	override void OnInit()
	{
		super.OnInit();
		GetPermissionManager().AddPermissionType({QuestServer.PERM_ADMIN});
		GetPermissionManager().AddPermissionType({QuestServer.PERM_WINDOW});
	}
};

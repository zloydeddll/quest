modded class PlayerBase
{
	// > 0: this character is a quest giver (spawned by the server, no player behind it)
	protected int m_QuestNpcId;

	override void Init()
	{
		super.Init();
		RegisterNetSyncVariableInt("m_QuestNpcId");
	}

	void Quest_SetNpc(int id)
	{
		m_QuestNpcId = id;
		SetSynchDirty();
	}

	int Quest_GetNpcId()
	{
		return m_QuestNpcId;
	}

	override void SetActions(out TInputActionMap InputActionMap)
	{
		super.SetActions(InputActionMap);
		// only «Talk»: the answers are picked in the dialog panel itself (mouse wheel, F)
		AddAction(ActionQuestTalk, InputActionMap);
	}

	override void EEKilled(Object killer)
	{
		super.EEKilled(killer);
		if (GetGame().IsServer() && QuestServer.Get())
			QuestServer.Get().OnKill(killer, this);
	}

	override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
	{
		super.OnRPC(sender, rpc_type, ctx);
		if (rpc_type != QUEST_RPC)
			return;
		int op;
		if (!ctx.Read(op))
			return;
		if (GetGame().IsDedicatedServer())
		{
			// a client talks only through its own character
			if (!sender || !GetIdentity() || sender.GetId() != GetIdentity().GetId())
				return;
			if (QuestServer.Get())
				QuestServer.Get().OnAdminRPC(this, sender, op, ctx);
		}
		else
		{
			QuestClient.OnRPC(op, ctx);
		}
	}
};

// no vanilla actions on a quest giver (feed, give a drink, check the pulse, bandage, restrain...): they all
// use the «target is a man» condition. «Talk» has no target condition and stays.
modded class CCTMan
{
	override bool Can(PlayerBase player, ActionTarget target)
	{
		if (target)
		{
			PlayerBase body = PlayerBase.Cast(target.GetObject());
			if (body && body.Quest_GetNpcId() > 0)
				return false;
		}
		return super.Can(player, target);
	}
};

// zombies and animals killed by a player: «kill» conditions
modded class ZombieBase
{
	override void EEKilled(Object killer)
	{
		super.EEKilled(killer);
		if (GetGame().IsServer() && QuestServer.Get())
			QuestServer.Get().OnKill(killer, this);
	}
};

modded class AnimalBase
{
	override void EEKilled(Object killer)
	{
		super.EEKilled(killer);
		if (GetGame().IsServer() && QuestServer.Get())
			QuestServer.Get().OnKill(killer, this);
	}
};

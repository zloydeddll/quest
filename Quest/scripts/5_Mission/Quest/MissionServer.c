modded class MissionServer
{
	override void OnInit()
	{
		super.OnInit();
		QuestServer.Start();
	}

	override void InvokeOnConnect(PlayerBase player, PlayerIdentity identity)
	{
		super.InvokeOnConnect(player, identity);
		if (QuestServer.Get())
			QuestServer.Get().SendNpcs(player);
	}

	override void PlayerDisconnected(PlayerBase player, PlayerIdentity identity, string uid)
	{
		if (QuestServer.Get() && identity)
			QuestServer.Get().OnPlayerDisconnected(identity.GetPlainId());
		super.PlayerDisconnected(player, identity, uid);
	}
};

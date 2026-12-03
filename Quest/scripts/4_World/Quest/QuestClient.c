// Client: quest givers near the player, the open dialog, the data of the VPP window.

class QuestClientNpc
{
	int Id;
	string Name;
	int Kind;
	vector Pos;
	float Radius;
};

class QuestClient
{
	static ref array<ref QuestClientNpc> s_Npcs = new array<ref QuestClientNpc>();

	// the open dialog (the answers are the actions ActionQuestAnswer0..7)
	static bool s_Open;
	static bool s_Visible;               // the panel is shown (looking at the quest giver): the answers appear only then
	static int s_NpcId;
	static string s_Name;
	static string s_Text;
	static ref array<string> s_Answers = new array<string>();
	static int s_Version;
	static int s_ClosedAt = -100000;     // game time of the last close: F still held must not start «Talk» again

	// the VPP window
	static ref array<ref QuestNpc> s_AdminNpcs = new array<ref QuestNpc>();
	static ref array<ref QuestDef> s_AdminQuests = new array<ref QuestDef>();
	static int s_AdminVersion;
	static string s_AdminMsg;
	static int s_AdminMsgVersion;

	static void OnRPC(int op, ParamsReadContext ctx)
	{
		if (op == QuestMsg.NPCS)
		{
			s_Npcs.Clear();
			int count;
			if (!ctx.Read(count))
				return;
			for (int i = 0; i < count; i++)
			{
				QuestClientNpc n = new QuestClientNpc();
				if (!ctx.Read(n.Id) || !ctx.Read(n.Name) || !ctx.Read(n.Kind) || !ctx.Read(n.Pos) || !ctx.Read(n.Radius))
					return;
				s_Npcs.Insert(n);
			}
			return;
		}
		if (op == QuestMsg.DIALOG)
		{
			int id;
			string name;
			string text;
			array<string> answers = new array<string>();
			if (!ctx.Read(id) || !ctx.Read(name) || !QuestUtil.ReadText(ctx, text) || !ctx.Read(answers))
				return;
			s_Open = true;
			s_NpcId = id;
			s_Name = name;
			s_Text = text;
			s_Answers = answers;
			s_Version++;
			return;
		}
		if (op == QuestMsg.DIALOG_CLOSE)
		{
			Close();
			return;
		}
		if (op == QuestMsg.ADMIN_DATA)
		{
			array<ref QuestNpc> npcs = new array<ref QuestNpc>();
			array<ref QuestDef> quests = new array<ref QuestDef>();
			int npcCount;
			if (!ctx.Read(npcCount))
				return;
			for (int ni = 0; ni < npcCount; ni++)
			{
				QuestNpc an = QuestUtil.ReadNpc(ctx);
				if (!an)
					return;
				npcs.Insert(an);
			}
			int questCount;
			if (!ctx.Read(questCount))
				return;
			for (int qi = 0; qi < questCount; qi++)
			{
				QuestDef aq = QuestUtil.ReadQuest(ctx);
				if (!aq)
					return;
				quests.Insert(aq);
			}
			s_AdminNpcs = npcs;
			s_AdminQuests = quests;
			s_AdminVersion++;
			return;
		}
		if (op == QuestMsg.ADMIN_MSG)
		{
			string msg;
			if (ctx.Read(msg))
			{
				s_AdminMsg = msg;
				s_AdminMsgVersion++;
			}
			return;
		}
	}

	static void Close()
	{
		if (s_Open && GetGame())
			s_ClosedAt = GetGame().GetTime();
		s_Open = false;
		s_Answers.Clear();
		s_Version++;
	}

	// «Talk»: looking at a quest giver nearby, or standing in an area quest giver
	static bool CanTalk(PlayerBase player, ActionTarget target)
	{
		if (!player || s_Open)
			return false;
		if (GetGame().GetTime() - s_ClosedAt < 1200)
			return false;
		if (target)
		{
			PlayerBase body = PlayerBase.Cast(target.GetObject());
			if (body && body.Quest_GetNpcId() > 0)
			{
				float r = 3;
				foreach (QuestClientNpc looked : s_Npcs)
				{
					if (looked.Id == body.Quest_GetNpcId())
						r = Math.Max(looked.Radius, 2.5);
				}
				return vector.Distance(player.GetPosition(), body.GetPosition()) <= r;
			}
		}
		vector me = player.GetPosition();
		foreach (QuestClientNpc n : s_Npcs)
		{
			if (n.Kind != QuestNpcKind.AREA)
				continue;
			float dx = me[0] - n.Pos[0];
			float dz = me[2] - n.Pos[2];
			if (dx * dx + dz * dz <= n.Radius * n.Radius)
				return true;
		}
		return false;
	}

	static string AnswerText(int index)
	{
		if (index >= 0 && index < s_Answers.Count())
			return s_Answers[index];
		return "";
	}

	static bool HasAnswer(int index)
	{
		return s_Open && s_Visible && index >= 0 && index < s_Answers.Count();
	}

	// ---------------------------------------------------------------- the VPP window

	static void Send(ScriptRPC rpc)
	{
		PlayerBase p = PlayerBase.Cast(GetGame().GetPlayer());
		if (p)
			rpc.Send(p, QUEST_RPC, true, null);
	}

	static void SendAnswer(int index)
	{
		if (!HasAnswer(index))
			return;
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.TALK_ANSWER);
		rpc.Write(index);
		Send(rpc);
	}

	static void AdminRequest()
	{
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.ADMIN_REQUEST);
		Send(rpc);
	}

	static void AdminSaveNpc(QuestNpc n, bool moveHere)
	{
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.ADMIN_NPC_SAVE);
		rpc.Write(moveHere);
		QuestUtil.WriteNpc(rpc, n);
		Send(rpc);
	}

	static void AdminDeleteNpc(int id)
	{
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.ADMIN_NPC_DELETE);
		rpc.Write(id);
		Send(rpc);
	}

	static void AdminSaveQuest(QuestDef q)
	{
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.ADMIN_QUEST_SAVE);
		QuestUtil.WriteQuest(rpc, q);
		Send(rpc);
	}

	static void AdminDeleteQuest(int id)
	{
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.ADMIN_QUEST_DELETE);
		rpc.Write(id);
		Send(rpc);
	}
};

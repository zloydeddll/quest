// Server: quest givers in the world, dialogs, quest progress, rewards, the admin commands of the VPP window.

class QuestTalkKind
{
	static const int CUSTOM = 0;     // (unused: the older linear talk)
	static const int ASK = 1;        // ask for a quest
	static const int ACCEPT = 2;
	static const int DECLINE = 3;
	static const int PROGRESS = 4;   // about a taken quest that is not done yet
	static const int TURNIN = 5;     // hand a quest in
	static const int BYE = 6;
	static const int NODE = 7;       // an answer of the current line of the conversation (Arg = its index)
	static const int AGAIN = 8;      // start the conversation again
	static const int PAGE = 9;
};

class QuestTalkOption
{
	string Text;
	int Kind;
	int Arg;

	void QuestTalkOption(string text, int kind, int arg)
	{
		Text = text;
		Kind = kind;
		Arg = arg;
	}
};

class QuestTalkState
{
	int NpcId;
	int NodeId;                      // the line being shown
	int AfterNode;                   // the line to go on with after a quest offered by an answer
	string Text;
	ref array<ref QuestTalkOption> AllOptions;
	ref array<ref QuestTalkOption> Options = new array<ref QuestTalkOption>();
};

class QuestServer
{
	static const string DIR = "$profile:Quest";
	static const string FILE = "$profile:Quest/quests.json";
	static const string PLAYERS_DIR = "$profile:Quest/players";
	static const string PERM_ADMIN = "Quest:Admin";
	static const string PERM_WINDOW = "MenuQuestAdmin";
	static const int TICK_MS = 2000;

	protected static ref QuestServer s_Instance;

	protected ref QuestDB m_DB;
	protected ref map<int, PlayerBase> m_NpcObjects = new map<int, PlayerBase>();
	protected ref map<string, ref QuestPlayer> m_Players = new map<string, ref QuestPlayer>();
	protected ref map<string, ref QuestTalkState> m_Talks = new map<string, ref QuestTalkState>();
	protected ref array<string> m_Dirty = new array<string>();

	static QuestServer Get()
	{
		return s_Instance;
	}

	static void Start()
	{
		if (s_Instance)
			return;
		Print("[Quest] starting the server part...");
		s_Instance = new QuestServer();
		s_Instance.Init();
	}

	protected void Init()
	{
		if (!FileExist(DIR))
			MakeDirectory(DIR);
		if (!FileExist(PLAYERS_DIR))
			MakeDirectory(PLAYERS_DIR);
		LoadDB();
		foreach (QuestNpc n : m_DB.Npcs)
			SpawnNpc(n);
		#ifdef KPK
		KPK_Server.s_OnTaskAbort.Insert(OnKpkAbort);
		#endif
		GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(Tick, TICK_MS, true);
		Print("[Quest] server started: quest givers " + m_DB.Npcs.Count() + ", quests " + m_DB.Quests.Count());
	}

	// ================================================================= files

	protected void LoadDB()
	{
		m_DB = new QuestDB();
		if (!FileExist(FILE))
		{
			SaveDB();
			return;
		}
		string text = QuestUtil.ReadFile(FILE);
		string error;
		JsonSerializer json = new JsonSerializer();
		QuestDB loaded = new QuestDB();
		if (!json.ReadFromString(loaded, text, error))
		{
			// a broken file is not overwritten: fix it with the server stopped
			Print("[Quest] !!! quests.json has an error, nothing loaded (the file is left as it is): " + error);
			m_DB.NextNpcId = 100000;     // never clash with the ids in the broken file if something gets saved
			m_DB.NextQuestId = 100000;
			return;
		}
		m_DB = loaded;
		bool emptyLoad = (!loaded.Npcs || loaded.Npcs.Count() == 0) && (!loaded.Quests || loaded.Quests.Count() == 0);
		if (emptyLoad && text.Length() > 200)
		{
			// the file has text but nothing came out of it: keep it aside before anything is saved over it
			string aside = DIR + "/quests_unreadable_" + GetGame().GetTime() + ".json";
			CopyFile(FILE, aside);
			Print("[Quest] !!! quests.json has " + text.Length() + " bytes but no quest givers / quests were read; a copy: " + aside);
		}
		else if (!emptyLoad)
		{
			// the last file that loaded with something in it
			CopyFile(FILE, DIR + "/quests_backup.json");
		}
		if (!m_DB.Npcs)
			m_DB.Npcs = new array<ref QuestNpc>();
		if (!m_DB.Quests)
			m_DB.Quests = new array<ref QuestDef>();
		foreach (QuestNpc fixNpc : m_DB.Npcs)
		{
			QuestUtil.MakeNodes(fixNpc);
			if (fixNpc.Id >= m_DB.NextNpcId)
				m_DB.NextNpcId = fixNpc.Id + 1;
		}
		foreach (QuestDef fixQuest : m_DB.Quests)
		{
			if (!fixQuest.Objectives)
				fixQuest.Objectives = new array<string>();
			if (!fixQuest.Rewards)
				fixQuest.Rewards = new array<string>();
			if (fixQuest.Id >= m_DB.NextQuestId)
				m_DB.NextQuestId = fixQuest.Id + 1;
		}
	}

	protected void SaveDB()
	{
		JsonFileLoader<QuestDB>.JsonSaveFile(FILE, m_DB);
	}

	protected string PlayerFile(string steamId)
	{
		return PLAYERS_DIR + "/" + steamId + ".json";
	}

	protected QuestPlayer Data(string steamId)
	{
		QuestPlayer data;
		if (m_Players.Find(steamId, data))
			return data;
		data = new QuestPlayer();
		string path = PlayerFile(steamId);
		if (FileExist(path))
		{
			string text = QuestUtil.ReadFile(path);
			string error;
			JsonSerializer json = new JsonSerializer();
			QuestPlayer loaded = new QuestPlayer();
			if (json.ReadFromString(loaded, text, error))
			{
				data = loaded;
				if (!data.Active)
					data.Active = new array<ref QuestActive>();
				if (!data.Done)
					data.Done = new array<int>();
				if (!data.Talked)
					data.Talked = new array<int>();
				// quests deleted while the player was away
				for (int ai = data.Active.Count() - 1; ai >= 0; ai--)
				{
					if (!FindQuest(data.Active[ai].QuestId))
						data.Active.Remove(ai);
				}
			}
			else
			{
				Print("[Quest] !!! " + path + " has an error: " + error);
			}
		}
		m_Players.Set(steamId, data);
		return data;
	}

	protected void MarkDirty(string steamId)
	{
		if (m_Dirty.Find(steamId) < 0)
			m_Dirty.Insert(steamId);
	}

	protected void SaveDirty()
	{
		foreach (string sid : m_Dirty)
		{
			QuestPlayer data;
			if (m_Players.Find(sid, data))
				JsonFileLoader<QuestPlayer>.JsonSaveFile(PlayerFile(sid), data);
		}
		m_Dirty.Clear();
	}

	void OnPlayerDisconnected(string steamId)
	{
		SaveDirty();
		m_Talks.Remove(steamId);
		m_Players.Remove(steamId);
	}

	// ================================================================= lookups

	QuestNpc FindNpc(int id)
	{
		foreach (QuestNpc n : m_DB.Npcs)
		{
			if (n.Id == id)
				return n;
		}
		return null;
	}

	QuestDef FindQuest(int id)
	{
		foreach (QuestDef q : m_DB.Quests)
		{
			if (q.Id == id)
				return q;
		}
		return null;
	}

	protected QuestActive FindActive(QuestPlayer data, int questId)
	{
		foreach (QuestActive a : data.Active)
		{
			if (a.QuestId == questId)
				return a;
		}
		return null;
	}

	protected string NpcName(int id)
	{
		QuestNpc n = FindNpc(id);
		if (n)
			return n.Name;
		return "квестовику";
	}

	protected static float Dist2D(vector a, vector b)
	{
		float dx = a[0] - b[0];
		float dz = a[2] - b[2];
		return Math.Sqrt(dx * dx + dz * dz);
	}

	protected bool Available(QuestPlayer data, QuestDef q)
	{
		// a quest still being filled in (no conditions) is not offered
		if (q.Objectives.Count() == 0 || BadLines(q) != "")
			return false;
		if (FindActive(data, q.Id))
			return false;
		if (!q.Repeatable && data.Done.Find(q.Id) >= 0)
			return false;
		if (q.Requires > 0 && data.Done.Find(q.Requires) < 0)
			return false;
		return true;
	}

	// ================================================================= quest givers in the world

	protected void SpawnNpc(QuestNpc n)
	{
		DespawnNpc(n.Id);
		if (n.Kind != QuestNpcKind.SURVIVOR)
			return;
		vector pos = n.Pos;
		pos[1] = pos[1] + n.Height;
		PlayerBase body = PlayerBase.Cast(GetGame().CreateObject(n.ClassName, pos, false, true, true));
		if (!body)
		{
			Print("[Quest] !!! cannot create the quest giver «" + n.Name + "»: class " + n.ClassName + " (must be a survivor, e.g. SurvivorM_Mirek)");
			return;
		}
		body.Quest_SetNpc(n.Id);
		body.SetPosition(pos);
		body.SetOrientation(Vector(n.Yaw, 0, 0));
		body.SetAllowDamage(false);
		if (n.Scale > 0 && Math.AbsFloat(n.Scale - 1) > 0.01)
			body.SetScale(n.Scale);
		array<string> gear = QuestUtil.List(n.Gear);
		foreach (string cls : gear)
		{
			if (!body.GetInventory().CreateInInventory(cls))
				Print("[Quest] quest giver «" + n.Name + "»: could not put on " + cls);
		}
		m_NpcObjects.Set(n.Id, body);
	}

	protected void DespawnNpc(int id)
	{
		PlayerBase body;
		if (m_NpcObjects.Find(id, body))
		{
			if (body)
				GetGame().ObjectDelete(body);
			m_NpcObjects.Remove(id);
		}
	}

	// keep them where the admin put them (they can be pushed)
	protected void HoldNpcs()
	{
		foreach (int id, PlayerBase body : m_NpcObjects)
		{
			if (!body)
				continue;
			QuestNpc n = FindNpc(id);
			if (!n)
				continue;
			if (Dist2D(body.GetPosition(), n.Pos) > 1.0)
			{
				vector back = n.Pos;
				back[1] = back[1] + n.Height;
				body.SetPosition(back);
				body.SetOrientation(Vector(n.Yaw, 0, 0));
			}
		}
	}

	// the list every client gets: «Talk» near an area quest giver
	void SendNpcs(PlayerBase player)
	{
		if (!player || !player.GetIdentity())
			return;
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.NPCS);
		int count = m_DB.Npcs.Count();
		rpc.Write(count);
		foreach (QuestNpc n : m_DB.Npcs)
		{
			rpc.Write(n.Id);
			rpc.Write(n.Name);
			rpc.Write(n.Kind);
			rpc.Write(n.Pos);
			rpc.Write(n.Radius);
		}
		rpc.Send(player, QUEST_RPC, true, player.GetIdentity());
	}

	protected void BroadcastNpcs()
	{
		array<Man> players = new array<Man>();
		GetGame().GetPlayers(players);
		foreach (Man m : players)
			SendNpcs(PlayerBase.Cast(m));
	}

	// ================================================================= tick: progress, distance

	protected void Tick()
	{
		HoldNpcs();
		array<Man> players = new array<Man>();
		GetGame().GetPlayers(players);
		foreach (Man m : players)
		{
			PlayerBase p = PlayerBase.Cast(m);
			if (!p || !p.GetIdentity() || !p.IsAlive())
				continue;
			string sid = p.GetIdentity().GetPlainId();
			UpdateProgress(p, sid);
			CheckTalkDistance(p, sid);
		}
		SaveDirty();
	}

	protected array<EntityAI> Items(PlayerBase p)
	{
		array<EntityAI> items = new array<EntityAI>();
		p.GetInventory().EnumerateInventory(InventoryTraversalType.PREORDER, items);
		EntityAI hands = p.GetHumanInventory().GetEntityInHands();
		if (hands && items.Find(hands) < 0)
		{
			array<EntityAI> inHands = new array<EntityAI>();
			hands.GetInventory().EnumerateInventory(InventoryTraversalType.PREORDER, inHands);
			if (inHands.Find(hands) < 0)
				inHands.Insert(hands);
			foreach (EntityAI h : inHands)
			{
				if (items.Find(h) < 0)
					items.Insert(h);
			}
		}
		return items;
	}

	// how much one item counts: rounds of an ammo pile, quantity of a stack, else 1
	protected static int Amount(ItemBase ib)
	{
		Magazine mag = Magazine.Cast(ib);
		if (mag && mag.IsAmmoPile())
			return mag.GetAmmoCount();
		if (ib.CanBeSplit())
		{
			int q = ib.GetQuantity();
			return Math.Max(1, q);
		}
		return 1;
	}

	protected int CountItems(PlayerBase p, array<EntityAI> items, string cls)
	{
		int total = 0;
		foreach (EntityAI e : items)
		{
			ItemBase ib = ItemBase.Cast(e);
			if (!ib || ib == p || ib.IsRuined() || !ib.IsKindOf(cls))
				continue;
			total += Amount(ib);
		}
		return total;
	}

	// Reserve from a shared inventory snapshot, matching derived classes before their bases.
	protected bool PlanTurnIn(QuestDef q, array<EntityAI> items, map<ItemBase, int> reserved, array<int> progress = null)
	{
		array<ref QuestObjective> takes = new array<ref QuestObjective>();
		map<QuestObjective, int> indices = new map<QuestObjective, int>();
		for (int index = 0; index < q.Objectives.Count(); index++)
		{
			QuestObjective o = QuestObjective.Parse(q.Objectives[index]);
			if (!o || o.Type != QuestObjType.ITEM || !o.Take)
				continue;
			int at = takes.Count();
			for (int i = 0; i < takes.Count(); i++)
			{
				if (o.Cls != takes[i].Cls && GetGame().IsKindOf(o.Cls, takes[i].Cls))
				{
					at = i;
					break;
				}
			}
			takes.InsertAt(o, at);
			indices.Set(o, index);
		}
		bool enough = true;
		foreach (QuestObjective take : takes)
		{
			int left = take.Need;
			foreach (EntityAI entity : items)
			{
				ItemBase item = ItemBase.Cast(entity);
				if (!item || item.IsRuined() || !item.IsKindOf(take.Cls))
					continue;
				int used = 0;
				reserved.Find(item, used);
				int amount = Math.Min(left, Amount(item) - used);
				if (amount <= 0)
					continue;
				reserved.Set(item, used + amount);
				left -= amount;
				if (left == 0)
					break;
			}
			if (progress)
				progress[indices.Get(take)] = take.Need - left;
			if (left > 0)
				enough = false;
		}
		return enough;
	}

	protected void ConsumeTurnIn(array<EntityAI> items, map<ItemBase, int> reserved)
	{
		// In the reverse inventory order, children are consumed before their containers.
		for (int i = items.Count() - 1; i >= 0; i--)
		{
			ItemBase item = ItemBase.Cast(items[i]);
			int used;
			if (!item || !reserved.Find(item, used))
				continue;
			int remaining = Amount(item) - used;
			Magazine mag = Magazine.Cast(item);
			if (remaining <= 0)
				GetGame().ObjectDelete(item);
			else if (mag && mag.IsAmmoPile())
				mag.ServerSetAmmoCount(remaining);
			else
				item.SetQuantity(remaining);
		}
	}

	protected bool Met(QuestObjective o, int count)
	{
		if (o.Type == QuestObjType.VISIT || o.Type == QuestObjType.TALK)
			return count >= 1;
		return count >= o.Need;
	}

	protected void EnsureCounts(QuestActive a, int n)
	{
		while (a.Count.Count() < n)
			a.Count.Insert(0);
	}

	protected bool AllMet(QuestDef q, QuestActive a)
	{
		if (q.Objectives.Count() == 0)
			return false;
		EnsureCounts(a, q.Objectives.Count());
		for (int i = 0; i < q.Objectives.Count(); i++)
		{
			QuestObjective o = QuestObjective.Parse(q.Objectives[i]);
			if (!o || !Met(o, a.Count[i]))
				return false;
		}
		return true;
	}

	protected void UpdateProgress(PlayerBase p, string sid)
	{
		QuestPlayer data = Data(sid);
		if (data.Active.Count() == 0)
			return;
		array<EntityAI> items = Items(p);
		foreach (QuestActive a : data.Active)
		{
			QuestDef q = FindQuest(a.QuestId);
			if (!q)
				continue;
			EnsureCounts(a, q.Objectives.Count());
			array<int> turnInCounts = new array<int>();
			turnInCounts.Resize(q.Objectives.Count());
			map<ItemBase, int> reserved = new map<ItemBase, int>();
			PlanTurnIn(q, items, reserved, turnInCounts);
			bool changed = false;
			for (int i = 0; i < q.Objectives.Count(); i++)
			{
				QuestObjective o = QuestObjective.Parse(q.Objectives[i]);
				if (!o)
					continue;
				if (o.Type == QuestObjType.ITEM)
				{
					int have = turnInCounts[i];
					if (!o.Take)
						have = Math.Min(CountItems(p, items, o.Cls), o.Need);
					if (have != a.Count[i])
					{
						a.Count[i] = have;
						changed = true;
					}
				}
				else if (o.Type == QuestObjType.VISIT && a.Count[i] < 1 && Dist2D(p.GetPosition(), o.Pos) <= o.Radius)
				{
					a.Count[i] = 1;
					changed = true;
					Notify(p, "Задание: " + q.Title, "Место посещено: " + o.Name);
				}
			}
			AfterChange(p, sid, q, a, changed);
		}
	}

	// after any change of the counts: KPK, the «conditions met» notification
	protected void AfterChange(PlayerBase p, string sid, QuestDef q, QuestActive a, bool changed)
	{
		bool all = AllMet(q, a);
		if (all && !a.Ready)
		{
			a.Ready = true;
			changed = true;
			Notify(p, "Задание: " + q.Title, "Условия задания выполнены. Вернитесь к: " + NpcName(q.NpcId));
		}
		else if (!all && a.Ready)
		{
			a.Ready = false;
			changed = true;
		}
		if (changed)
		{
			MarkDirty(sid);
			KpkUpdate(sid, q, a, 0);
		}
	}

	// killed by a player (zombies, animals: DayZCreatureAI; players and survivors: PlayerBase)
	void OnKill(Object killer, EntityAI victim)
	{
		PlayerBase p = PlayerBase.Cast(killer);
		EntityAI source = EntityAI.Cast(killer);
		if (!p && source)
			p = PlayerBase.Cast(source.GetHierarchyRootPlayer());
		if (!p || p == victim || !p.GetIdentity())
			return;
		string sid = p.GetIdentity().GetPlainId();
		QuestPlayer data = Data(sid);
		foreach (QuestActive a : data.Active)
		{
			QuestDef q = FindQuest(a.QuestId);
			if (!q)
				continue;
			EnsureCounts(a, q.Objectives.Count());
			bool changed = false;
			for (int i = 0; i < q.Objectives.Count(); i++)
			{
				QuestObjective o = QuestObjective.Parse(q.Objectives[i]);
				if (o && o.Type == QuestObjType.KILL && a.Count[i] < o.Need && victim.IsKindOf(o.Cls))
				{
					a.Count[i] = a.Count[i] + 1;
					changed = true;
				}
			}
			AfterChange(p, sid, q, a, changed);
		}
	}

	// ================================================================= texts

	static string ItemName(string cls)
	{
		array<string> roots = {"CfgVehicles", "CfgMagazines", "CfgWeapons"};
		foreach (string root : roots)
		{
			string name;
			if (GetGame().ConfigGetText(root + " " + cls + " displayName", name) && name != "")
			{
				if (name.IndexOf("#") == 0)
					name = Widget.TranslateString(name);
				return name;
			}
		}
		return cls;
	}

	protected string KillName(string cls)
	{
		string low = cls;
		low.ToLower();
		if (low == "zombiebase" || low == "dayzinfected")
			return "заражённые";
		if (low == "animalbase" || low == "dayzanimal")
			return "животные";
		if (low == "survivorbase" || low == "playerbase" || low == "man")
			return "люди";
		return ItemName(cls);
	}

	protected string ObjectiveText(QuestObjective o)
	{
		if (o.Type == QuestObjType.ITEM)
		{
			string itemText = "Принести: " + ItemName(o.Cls);
			if (o.Take)
				itemText += " (заберут)";
			return itemText;
		}
		if (o.Type == QuestObjType.VISIT)
			return "Посетить: " + o.Name;
		if (o.Type == QuestObjType.KILL)
			return "Убить: " + KillName(o.Cls);
		if (o.Type == QuestObjType.TALK)
			return "Поговорить: " + NpcName(o.NpcId);
		return "?";
	}

	// "• Принести: Батарейка 9V — 4 / 15"
	protected string ProgressLines(QuestDef q, QuestActive a)
	{
		string text = "";
		for (int i = 0; i < q.Objectives.Count(); i++)
		{
			QuestObjective o = QuestObjective.Parse(q.Objectives[i]);
			if (!o)
				continue;
			int count = 0;
			if (a && i < a.Count.Count())
				count = a.Count[i];
			string line = "• " + ObjectiveText(o);
			if (o.Type == QuestObjType.ITEM || o.Type == QuestObjType.KILL)
			{
				if (a)
					line += " — " + count + " / " + o.Need;
				else
					line += " — " + o.Need + " шт.";
			}
			else if (a)
			{
				if (count >= 1)
					line += " — выполнено";
				else
					line += " — нет";
			}
			text += line + "\n";
		}
		return text;
	}

	protected string RewardLines(QuestDef q)
	{
		string text = "";
		foreach (string line : q.Rewards)
		{
			QuestReward r = QuestReward.Parse(line);
			if (!r)
				continue;
			if (r.Type == QuestRewardType.ITEM)
				text += "• " + ItemName(r.Cls) + " × " + r.Count + "\n";
			else
				text += "• информация\n";
		}
		return text;
	}

	protected string RewardShort(QuestDef q)
	{
		string text = RewardLines(q);
		text.Replace("• ", "");
		text.Replace("\n", ", ");
		if (text.Length() >= 2)
			text = text.Substring(0, text.Length() - 2);
		return text;
	}

	protected string Describe(QuestDef q, QuestActive a)
	{
		string text = "Задача:\n" + ProgressLines(q, a);
		string rewards = RewardLines(q);
		if (rewards != "")
			text += "\nНаграда:\n" + rewards;
		return text;
	}

	// "4 / 15" for one condition, "2 / 3 условий" for several
	protected string ProgressShort(QuestDef q, QuestActive a)
	{
		if (a.Ready)
			return "условия выполнены";
		int total = 0;
		int met = 0;
		string single = "";
		for (int i = 0; i < q.Objectives.Count(); i++)
		{
			QuestObjective o = QuestObjective.Parse(q.Objectives[i]);
			if (!o)
				continue;
			total++;
			if (Met(o, a.Count[i]))
				met++;
			if (o.Type == QuestObjType.ITEM || o.Type == QuestObjType.KILL)
				single = a.Count[i].ToString() + " / " + o.Need;
		}
		if (total == 1 && single != "")
			return single;
		return met.ToString() + " / " + total + " условий";
	}

	// ================================================================= KPK (optional)

	protected void KpkUpdate(string sid, QuestDef q, QuestActive a, int status)
	{
		#ifdef KPK
		KPK_Server kpk = KPK_Server.Get();
		if (!kpk)
			return;
		string kid = "quest_" + q.Id;
		string progress = "";
		if (a)
			progress = ProgressShort(q, a);
		else if (status == 1)
			progress = "выполнено";
		string description = q.Offer + "\n\n" + Describe(q, a);
		if (!kpk.UpdateTask(sid, kid, description, progress, status))
		{
			kpk.GiveTask(sid, kid, q.Title, description, NpcName(q.NpcId), RewardShort(q));
			kpk.UpdateTask(sid, kid, description, progress, status);
		}
		#endif
	}

	// the player aborted the quest in his KPK: drop it (it can be taken again)
	void OnKpkAbort(string sid, string taskId)
	{
		if (taskId.IndexOf("quest_") != 0)
			return;
		int abortId = taskId.Substring(6, taskId.Length() - 6).ToInt();
		QuestPlayer data = Data(sid);
		for (int i = data.Active.Count() - 1; i >= 0; i--)
		{
			if (data.Active[i].QuestId == abortId)
			{
				data.Active.Remove(i);
				MarkDirty(sid);
				Print("[Quest] " + sid + " aborted quest " + abortId + " in the KPK");
			}
		}
	}

	protected void KpkDone(string sid, QuestDef q, string info)
	{
		#ifdef KPK
		KPK_Server kpk = KPK_Server.Get();
		if (!kpk)
			return;
		string description = q.Offer + "\n\n" + Describe(q, null);
		if (info != "")
			description += "\nИнформация:\n" + info;
		kpk.UpdateTask(sid, "quest_" + q.Id, description, "выполнено", 1);
		#endif
	}

	// ================================================================= dialog

	void Notify(PlayerBase p, string title, string text)
	{
		if (!p || !p.GetIdentity())
			return;
		NotificationSystem.SendNotificationToPlayerIdentityExtended(p.GetIdentity(), 8, title, text, "set:ccgui_enforce image:MapUserMarker");
	}

	// the quest giver the player may talk to: the one he looks at, or the area he stands in
	QuestNpc FindTalkNpc(PlayerBase p, Object target)
	{
		if (!p)
			return null;
		PlayerBase body = PlayerBase.Cast(target);
		if (body && body.Quest_GetNpcId() > 0)
		{
			QuestNpc looked = FindNpc(body.Quest_GetNpcId());
			if (looked && vector.Distance(p.GetPosition(), body.GetPosition()) <= Math.Max(looked.Radius, 2.5) + 1.0)
				return looked;
		}
		foreach (QuestNpc n : m_DB.Npcs)
		{
			if (n.Kind == QuestNpcKind.AREA && Dist2D(p.GetPosition(), n.Pos) <= n.Radius)
				return n;
		}
		return null;
	}

	bool IsTalking(PlayerBase p)
	{
		if (!p || !p.GetIdentity())
			return false;
		return m_Talks.Contains(p.GetIdentity().GetPlainId());
	}

	bool HasAnswer(PlayerBase p, int index)
	{
		if (!p || !p.GetIdentity())
			return false;
		QuestTalkState st;
		if (!m_Talks.Find(p.GetIdentity().GetPlainId(), st))
			return false;
		return index >= 0 && index < st.Options.Count();
	}

	void StartTalk(PlayerBase p, Object target)
	{
		QuestNpc n = FindTalkNpc(p, target);
		if (!n || !p.GetIdentity())
			return;
		string sid = p.GetIdentity().GetPlainId();

		// «talk to ...» conditions of the quests taken elsewhere
		QuestPlayer data = Data(sid);
		foreach (QuestActive a : data.Active)
		{
			QuestDef q = FindQuest(a.QuestId);
			if (!q)
				continue;
			EnsureCounts(a, q.Objectives.Count());
			bool changed = false;
			for (int i = 0; i < q.Objectives.Count(); i++)
			{
				QuestObjective o = QuestObjective.Parse(q.Objectives[i]);
				if (o && o.Type == QuestObjType.TALK && o.NpcId == n.Id && a.Count[i] < 1)
				{
					a.Count[i] = 1;
					changed = true;
				}
			}
			AfterChange(p, sid, q, a, changed);
		}
		UpdateProgress(p, sid);

		QuestTalkState st = new QuestTalkState();
		st.NpcId = n.Id;
		m_Talks.Set(sid, st);
		BeginTalk(p, sid, n);
	}

	protected void AddOption(array<ref QuestTalkOption> options, string text, int kind, int arg)
	{
		if (text == "")
			text = "...";
		// the same text twice (two quests asked the same way): the second one gets more words
		foreach (QuestTalkOption other : options)
		{
			if (other.Text == text)
			{
				QuestDef q = FindQuest(arg);
				if (q)
					text = text + " («" + q.Title + "»)";
				break;
			}
		}
		options.Insert(new QuestTalkOption(text, kind, arg));
	}

	// the answers of the first step: quests to hand in, quests in progress, new quests, free questions, bye
	protected array<ref QuestTalkOption> StartOptions(string sid, QuestNpc n)
	{
		array<ref QuestTalkOption> options = new array<ref QuestTalkOption>();
		QuestPlayer data = Data(sid);
		AddTakenOptions(options, data, n);
		QuestNode first = QuestUtil.FirstNode(n);
		// the conversation can be gone through again: its quests are given only there
		bool treeAgain = false;
		if (n.RepeatTalk && first && first.Answers.Count() > 0)
			treeAgain = true;
		foreach (QuestDef free : m_DB.Quests)
		{
			if (free.NpcId != n.Id || !Available(data, free))
				continue;
			string ask = free.Ask.Trim();
			if (QuestUtil.QuestInTree(n, free.Id))
			{
				// not repeated: a quest the player said «Не сейчас» to stays reachable here
				if (treeAgain)
					continue;
				if (ask == "")
					ask = TreeAnswerText(n, free.Id);
			}
			if (ask != "")
				AddOption(options, ask, QuestTalkKind.ASK, free.Id);
		}
		if (n.RepeatTalk && first && first.Answers.Count() > 0)
			AddOption(options, "Поговорить ещё раз", QuestTalkKind.AGAIN, 0);
		options.Insert(new QuestTalkOption("До встречи", QuestTalkKind.BYE, 0));
		return options;
	}

	// ---- the conversation tree (QuestNpc.Nodes)

	// the answer of the conversation that gives a quest (its text as the player's question)
	protected string TreeAnswerText(QuestNpc n, int questId)
	{
		foreach (QuestNode node : n.Nodes)
		{
			foreach (QuestAnswer ans : node.Answers)
			{
				if (ans.QuestId == questId)
					return ans.Text;
			}
		}
		return "";
	}

	protected void BeginTalk(PlayerBase p, string sid, QuestNpc n)
	{
		QuestNode first = QuestUtil.FirstNode(n);
		if (!first)
		{
			ShowStart(p, sid, n, n.Greeting);
			return;
		}
		// gone through once and the conversation is not repeated: straight to the quests
		if (!n.RepeatTalk && Data(sid).Talked.Find(n.Id) >= 0)
		{
			ShowStart(p, sid, n, first.Text);
			return;
		}
		ShowNode(p, sid, n, first, "");
	}

	// the answers of a line; a line with no answers (left) ends the conversation: the quests are shown
	protected void ShowNode(PlayerBase p, string sid, QuestNpc n, QuestNode node, string before)
	{
		QuestTalkState st;
		if (!m_Talks.Find(sid, st))
			return;
		st.NodeId = node.Id;
		QuestPlayer data = Data(sid);
		array<ref QuestTalkOption> options = new array<ref QuestTalkOption>();
		// a player who comes back with a quest does not have to talk his way to it again
		QuestNode first = QuestUtil.FirstNode(n);
		if (first && first.Id == node.Id)
			AddTakenOptions(options, data, n);
		for (int i = 0; i < node.Answers.Count(); i++)
		{
			QuestAnswer a = node.Answers[i];
			if (a.QuestId > 0 && a.Next == 0)
			{
				QuestDef offered = FindQuest(a.QuestId);
				if (!offered || !Available(data, offered))
					continue;          // nothing behind this answer for this player any more
			}
			AddOption(options, a.Text, QuestTalkKind.NODE, i);
		}
		if (options.Count() == 0 || (options.Count() > 0 && !HasNodeOption(options)))
		{
			ShowStart(p, sid, n, before + node.Text);
			return;
		}
		options.Insert(new QuestTalkOption("До встречи", QuestTalkKind.BYE, 0));
		Show(p, sid, n, before + node.Text, options);
	}

	protected bool HasNodeOption(array<ref QuestTalkOption> options)
	{
		foreach (QuestTalkOption o : options)
		{
			if (o.Kind == QuestTalkKind.NODE)
				return true;
		}
		return false;
	}

	// quests of this quest giver the player has taken: hand in / ask about them
	protected void AddTakenOptions(array<ref QuestTalkOption> options, QuestPlayer data, QuestNpc n)
	{
		foreach (QuestDef taken : m_DB.Quests)
		{
			if (taken.NpcId != n.Id)
				continue;
			QuestActive a = FindActive(data, taken.Id);
			if (!a)
				continue;
			if (a.Ready)
				AddOption(options, "Задание «" + taken.Title + "» выполнено", QuestTalkKind.TURNIN, taken.Id);
			else
				AddOption(options, "Насчёт задания «" + taken.Title + "»", QuestTalkKind.PROGRESS, taken.Id);
		}
	}

	// the end of the conversation: quests to hand in, quests not tied to an answer, «again», bye.
	// Reaching it counts as having gone through the conversation.
	protected void ShowStart(PlayerBase p, string sid, QuestNpc n, string text)
	{
		QuestPlayer data = Data(sid);
		if (n.Nodes.Count() > 0 && data.Talked.Find(n.Id) < 0)
		{
			data.Talked.Insert(n.Id);
			MarkDirty(sid);
		}
		Show(p, sid, n, text, StartOptions(sid, n));
	}

	protected void Show(PlayerBase p, string sid, QuestNpc n, string text, array<ref QuestTalkOption> options)
	{
		QuestTalkState st;
		if (!m_Talks.Find(sid, st))
			return;
		st.Text = text;
		st.AllOptions = options;
		ShowPage(p, n, st, 0);
	}

	protected void ShowPage(PlayerBase p, QuestNpc n, QuestTalkState st, int page)
	{
		array<ref QuestTalkOption> options = st.AllOptions;
		st.Options = options;
		if (options.Count() > QUEST_MAX_ANSWERS)
		{
			// Reserve slots for the two navigation buttons and the final goodbye.
			int pageSize = QUEST_MAX_ANSWERS - 3;
			int count = options.Count() - 1;
			int start = page * pageSize;
			st.Options = new array<ref QuestTalkOption>();
			for (int i = start; i < Math.Min(start + pageSize, count); i++)
				st.Options.Insert(options[i]);
			if (page > 0)
				st.Options.Insert(new QuestTalkOption("Предыдущая страница", QuestTalkKind.PAGE, page - 1));
			if (start + pageSize < count)
				st.Options.Insert(new QuestTalkOption("Следующая страница", QuestTalkKind.PAGE, page + 1));
			st.Options.Insert(options[count]);
		}
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.DIALOG);
		rpc.Write(n.Id);
		rpc.Write(n.Name);
		QuestUtil.WriteText(rpc, st.Text);
		array<string> answers = new array<string>();
		foreach (QuestTalkOption o : st.Options)
			answers.Insert(o.Text);
		rpc.Write(answers);
		rpc.Send(p, QUEST_RPC, true, p.GetIdentity());
	}

	void CloseTalk(PlayerBase p, string sid)
	{
		m_Talks.Remove(sid);
		if (!p || !p.GetIdentity())
			return;
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.DIALOG_CLOSE);
		rpc.Send(p, QUEST_RPC, true, p.GetIdentity());
	}

	protected void CheckTalkDistance(PlayerBase p, string sid)
	{
		QuestTalkState st;
		if (!m_Talks.Find(sid, st))
			return;
		QuestNpc n = FindNpc(st.NpcId);
		if (!n)
		{
			CloseTalk(p, sid);
			return;
		}
		vector at = n.Pos;
		PlayerBase body;
		if (m_NpcObjects.Find(n.Id, body) && body)
			at = body.GetPosition();
		if (Dist2D(p.GetPosition(), at) > Math.Max(n.Radius, 3.0) + 3.0)
			CloseTalk(p, sid);
	}

	void OnAnswer(PlayerBase p, int index)
	{
		if (!p || !p.GetIdentity())
			return;
		string sid = p.GetIdentity().GetPlainId();
		QuestTalkState st;
		if (!m_Talks.Find(sid, st) || index < 0 || index >= st.Options.Count())
			return;
		QuestNpc n = FindNpc(st.NpcId);
		if (!n)
		{
			CloseTalk(p, sid);
			return;
		}
		QuestTalkOption op = st.Options[index];
		if (op.Kind == QuestTalkKind.PAGE)
		{
			ShowPage(p, n, st, op.Arg);
			return;
		}
		QuestDef q = FindQuest(op.Arg);
		QuestPlayer data = Data(sid);

		if (op.Kind == QuestTalkKind.BYE)
		{
			CloseTalk(p, sid);
		}
		else if (op.Kind == QuestTalkKind.AGAIN)
		{
			QuestNode again = QuestUtil.FirstNode(n);
			if (again)
				ShowNode(p, sid, n, again, "");
			else
				ShowStart(p, sid, n, n.Greeting);
		}
		else if (op.Kind == QuestTalkKind.NODE)
		{
			QuestNode line = QuestUtil.FindNode(n, st.NodeId);
			if (!line || op.Arg < 0 || op.Arg >= line.Answers.Count())
			{
				ShowStart(p, sid, n, n.Greeting);
				return;
			}
			QuestAnswer picked = line.Answers[op.Arg];
			QuestDef offerQ = FindQuest(picked.QuestId);
			QuestNode nextLine = QuestUtil.FindNode(n, picked.Next);
			if (offerQ && Available(data, offerQ))
			{
				st.AfterNode = picked.Next;
				array<ref QuestTalkOption> treeOffer = new array<ref QuestTalkOption>();
				treeOffer.Insert(new QuestTalkOption("Берусь", QuestTalkKind.ACCEPT, offerQ.Id));
				treeOffer.Insert(new QuestTalkOption("Не сейчас", QuestTalkKind.DECLINE, offerQ.Id));
				Show(p, sid, n, offerQ.Offer + "\n\n" + Describe(offerQ, null), treeOffer);
			}
			else if (nextLine)
			{
				ShowNode(p, sid, n, nextLine, "");
			}
			else
			{
				ShowStart(p, sid, n, "Ещё что-нибудь?");
			}
		}
		else if (op.Kind == QuestTalkKind.ASK && q)
		{
			st.AfterNode = 0;
			array<ref QuestTalkOption> offer = new array<ref QuestTalkOption>();
			offer.Insert(new QuestTalkOption("Берусь", QuestTalkKind.ACCEPT, q.Id));
			offer.Insert(new QuestTalkOption("Не сейчас", QuestTalkKind.DECLINE, q.Id));
			Show(p, sid, n, q.Offer + "\n\n" + Describe(q, null), offer);
		}
		else if (op.Kind == QuestTalkKind.ACCEPT && q)
		{
			if (Available(data, q))
				AcceptQuest(p, sid, q);
			ContinueAfterOffer(p, sid, n, st, q.Accept);
		}
		else if (op.Kind == QuestTalkKind.DECLINE)
		{
			ContinueAfterOffer(p, sid, n, st, "Как знаешь. Надумаешь — приходи.");
		}
		else if (op.Kind == QuestTalkKind.PROGRESS && q)
		{
			ShowStart(p, sid, n, q.Progress + "\n\n" + ProgressLines(q, FindActive(data, q.Id)));
		}
		else if (op.Kind == QuestTalkKind.TURNIN && q)
		{
			UpdateProgress(p, sid);
			QuestActive a = FindActive(data, q.Id);
			if (a && a.Ready)
			{
				string info;
				string error;
				if (!Complete(p, sid, q, a, info, error))
				{
					ShowStart(p, sid, n, error);
					return;
				}
				string doneText = q.Done;
				if (info != "")
					doneText += "\n\n" + info;
				ShowStart(p, sid, n, doneText);
			}
			else
			{
				ShowStart(p, sid, n, q.Progress + "\n\n" + ProgressLines(q, a));
			}
		}
		else
		{
			ShowStart(p, sid, n, n.Greeting);
		}
	}

	// after «Берусь» / «Не сейчас»: the line the answer led to, or the end of the conversation
	protected void ContinueAfterOffer(PlayerBase p, string sid, QuestNpc n, QuestTalkState st, string text)
	{
		QuestNode after = QuestUtil.FindNode(n, st.AfterNode);
		st.AfterNode = 0;
		if (after)
			ShowNode(p, sid, n, after, text + "\n\n");
		else
			ShowStart(p, sid, n, text);
	}

	protected void AcceptQuest(PlayerBase p, string sid, QuestDef q)
	{
		QuestPlayer data = Data(sid);
		QuestActive a = new QuestActive();
		a.QuestId = q.Id;
		EnsureCounts(a, q.Objectives.Count());
		data.Active.Insert(a);
		MarkDirty(sid);
		Print("[Quest] " + sid + " took quest #" + q.Id + " «" + q.Title + "»");
		#ifndef KPK
		Notify(p, "Новое задание", q.Title);
		#endif
		KpkUpdate(sid, q, a, 0);
		UpdateProgress(p, sid);
	}

	// Prepare rewards before touching the inventory or recording completion.
	protected bool Complete(PlayerBase p, string sid, QuestDef q, QuestActive a, out string info, out string error)
	{
		array<EntityAI> items = Items(p);
		map<ItemBase, int> reserved = new map<ItemBase, int>();
		if (!PlanTurnIn(q, items, reserved))
		{
			error = "Для сдачи задания не хватает предметов.";
			return false;
		}
		array<EntityAI> rewards = new array<EntityAI>();
		info = "";
		foreach (string rewLine : q.Rewards)
		{
			QuestReward r = QuestReward.Parse(rewLine);
			if (!r || (r.Type == QuestRewardType.ITEM && !PrepareReward(p, r, rewards)))
			{
				foreach (EntityAI reward : rewards)
					GetGame().ObjectDelete(reward);
				Print("[Quest] Could not prepare rewards for quest #" + q.Id + ": " + rewLine);
				error = "Не удалось выдать награду. Задание остаётся активным. Сообщите администратору.";
				return false;
			}
			if (r.Type == QuestRewardType.INFO)
			{
				if (info != "")
					info += "\n";
				info += r.Text;
			}
		}

		ConsumeTurnIn(items, reserved);
		foreach (EntityAI readyReward : rewards)
			p.GetInventory().TakeEntityToInventory(InventoryMode.SERVER, FindInventoryLocationType.ATTACHMENT | FindInventoryLocationType.CARGO, readyReward);

		QuestPlayer data = Data(sid);
		data.Active.Remove(data.Active.Find(a));
		if (data.Done.Find(q.Id) < 0)
			data.Done.Insert(q.Id);
		MarkDirty(sid);
		SaveDirty();
		Notify(p, "Задание выполнено", q.Title);
		KpkDone(sid, q, info);
		Print("[Quest] " + sid + " finished quest #" + q.Id + " «" + q.Title + "»");
		return true;
	}

	protected bool PrepareReward(PlayerBase p, QuestReward reward, array<EntityAI> prepared)
	{
		int left = reward.Count;
		while (left > 0)
		{
			// Bound work per server tick. A failure rolls back the entire reward.
			if (prepared.Count() >= 1000)
				return false;
			Object obj = GetGame().CreateObjectEx(reward.Cls, p.GetPosition(), ECE_PLACE_ON_SURFACE);
			EntityAI e = EntityAI.Cast(obj);
			if (!e)
			{
				if (obj)
					GetGame().ObjectDelete(obj);
				return false;
			}
			prepared.Insert(e);
			int units = 1;
			Magazine mag = Magazine.Cast(e);
			ItemBase ib = ItemBase.Cast(e);
			if (mag && mag.IsAmmoPile())
			{
				mag.ServerSetAmmoCount(Math.Min(left, mag.GetAmmoMax()));
				units = mag.GetAmmoCount();
			}
			else if (ib && ib.CanBeSplit())
			{
				ib.SetQuantity(Math.Min(left, ib.GetQuantityMax()));
				units = ib.GetQuantity();
			}
			if (units <= 0 || units > left)
				return false;
			left -= units;
		}
		return true;
	}

	// ================================================================= admin (the VPP window)

	protected bool IsAdmin(PlayerIdentity identity)
	{
		if (!identity || !GetPermissionManager())
			return false;
		return GetPermissionManager().VerifyPermission(identity.GetPlainId(), PERM_ADMIN, "", false);
	}

	protected void AdminMsg(PlayerBase p, string text)
	{
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.ADMIN_MSG);
		rpc.Write(text);
		rpc.Send(p, QUEST_RPC, true, p.GetIdentity());
	}

	protected void SendAdminData(PlayerBase p)
	{
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(QuestMsg.ADMIN_DATA);
		int npcCount = m_DB.Npcs.Count();
		rpc.Write(npcCount);
		foreach (QuestNpc n : m_DB.Npcs)
			QuestUtil.WriteNpc(rpc, n);
		int questCount = m_DB.Quests.Count();
		rpc.Write(questCount);
		foreach (QuestDef q : m_DB.Quests)
			QuestUtil.WriteQuest(rpc, q);
		rpc.Send(p, QUEST_RPC, true, p.GetIdentity());
	}

	// lines that cannot be read, for the status line
	protected string BadLines(QuestDef q)
	{
		string bad = "";
		foreach (string ol : q.Objectives)
		{
			if (!QuestObjective.Parse(ol))
				bad += " «" + ol + "»";
		}
		foreach (string rl : q.Rewards)
		{
			if (!QuestReward.Parse(rl))
				bad += " «" + rl + "»";
		}
		return bad;
	}

	void OnAdminRPC(PlayerBase p, PlayerIdentity sender, int op, ParamsReadContext ctx)
	{
		if (!p || !sender)
			return;
		// not an admin command: the player picked an answer in the dialog panel
		if (op == QuestMsg.TALK_ANSWER)
		{
			int answerIndex;
			if (ctx.Read(answerIndex))
				OnAnswer(p, answerIndex);
			return;
		}
		if (!IsAdmin(sender))
		{
			AdminMsg(p, "Нет права " + PERM_ADMIN + " (VPP → Permission Editor)");
			return;
		}

		if (op == QuestMsg.ADMIN_REQUEST)
		{
			SendAdminData(p);
			return;
		}

		if (op == QuestMsg.ADMIN_NPC_SAVE)
		{
			bool moveHere;
			if (!ctx.Read(moveHere))
				return;
			QuestNpc got = QuestUtil.ReadNpc(ctx);
			if (!got)
				return;
			QuestNpc npc = FindNpc(got.Id);
			bool created = false;
			if (!npc)
			{
				npc = got;
				npc.Id = m_DB.NextNpcId;
				m_DB.NextNpcId++;
				m_DB.Npcs.Insert(npc);
				created = true;
			}
			else
			{
				npc.Name = got.Name;
				npc.Kind = got.Kind;
				npc.ClassName = got.ClassName;
				npc.Gear = got.Gear;
				npc.Pos = got.Pos;
				npc.Yaw = got.Yaw;
				npc.Height = got.Height;
				npc.Scale = got.Scale;
				npc.Radius = got.Radius;
				npc.Greeting = got.Greeting;
				npc.Nodes = got.Nodes;
				npc.RepeatTalk = got.RepeatTalk;
			}
			QuestUtil.MakeNodes(npc);
			QuestNode firstLine = QuestUtil.FirstNode(npc);
			if (firstLine)
				npc.Greeting = firstLine.Text;
			if (moveHere || npc.Pos == vector.Zero)
				npc.Pos = p.GetPosition();
			npc.Radius = Math.Max(1.0, npc.Radius);
			if (npc.Scale <= 0)
				npc.Scale = 1;
			SaveDB();
			SpawnNpc(npc);
			BroadcastNpcs();
			SendAdminData(p);
			if (created)
				AdminMsg(p, "Квестовик #" + npc.Id + " «" + npc.Name + "» создан");
			else
				AdminMsg(p, "Квестовик #" + npc.Id + " «" + npc.Name + "» сохранён");
			return;
		}

		if (op == QuestMsg.ADMIN_NPC_DELETE)
		{
			int delNpc;
			if (!ctx.Read(delNpc))
				return;
			QuestNpc removed = FindNpc(delNpc);
			if (!removed)
				return;
			DespawnNpc(delNpc);
			m_DB.Npcs.Remove(m_DB.Npcs.Find(removed));
			foreach (QuestDef orphan : m_DB.Quests)
			{
				if (orphan.NpcId == delNpc)
					orphan.NpcId = 0;
			}
			array<Man> players = new array<Man>();
			GetGame().GetPlayers(players);
			foreach (Man man : players)
			{
				PlayerBase online = PlayerBase.Cast(man);
				if (!online || !online.GetIdentity())
					continue;
				string sid = online.GetIdentity().GetPlainId();
				QuestTalkState talk;
				if (m_Talks.Find(sid, talk) && talk.NpcId == delNpc)
					CloseTalk(online, sid);
			}
			SaveDB();
			BroadcastNpcs();
			SendAdminData(p);
			AdminMsg(p, "Квестовик #" + delNpc + " удалён. Его задания остались без квестовика");
			return;
		}

		if (op == QuestMsg.ADMIN_QUEST_SAVE)
		{
			QuestDef gotQ = QuestUtil.ReadQuest(ctx);
			if (!gotQ)
				return;
			string bad = BadLines(gotQ);
			if (bad != "")
			{
				AdminMsg(p, "Задание не сохранено. Исправьте строки:" + bad);
				return;
			}
			QuestDef quest = FindQuest(gotQ.Id);
			if (!quest)
			{
				gotQ.Id = m_DB.NextQuestId;
				m_DB.NextQuestId++;
				m_DB.Quests.Insert(gotQ);
				quest = gotQ;
			}
			else
			{
				int qi = m_DB.Quests.Find(quest);
				gotQ.Id = quest.Id;
				m_DB.Quests.Set(qi, gotQ);
				quest = gotQ;
			}
			if (quest.Requires == quest.Id)
				quest.Requires = 0;
			SaveDB();
			SendAdminData(p);
			AdminMsg(p, "Задание #" + quest.Id + " «" + quest.Title + "» сохранено");
			return;
		}

		if (op == QuestMsg.ADMIN_QUEST_DELETE)
		{
			int delQuest;
			if (!ctx.Read(delQuest))
				return;
			for (int qd = m_DB.Quests.Count() - 1; qd >= 0; qd--)
			{
				if (m_DB.Quests[qd].Id == delQuest)
					m_DB.Quests.Remove(qd);
			}
			SaveDB();
			// players who took it lose it: loaded players now, the rest when their file is loaded (Data)
			foreach (string holder, QuestPlayer holderData : m_Players)
			{
				for (int ai = holderData.Active.Count() - 1; ai >= 0; ai--)
				{
					if (holderData.Active[ai].QuestId == delQuest)
					{
						holderData.Active.Remove(ai);
						MarkDirty(holder);
					}
				}
			}
			string kpkNote = "";
			#ifdef KPK
			KPK_Server kpkDel = KPK_Server.Get();
			if (kpkDel)
				kpkNote = ", убрано из КПК у игроков: " + kpkDel.RemoveTaskEverywhere("quest_" + delQuest);
			#endif
			SendAdminData(p);
			AdminMsg(p, "Задание #" + delQuest + " удалено" + kpkNote);
			return;
		}
	}
};

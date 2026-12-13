// Quest: data, file format and the network helpers shared by the server and the client.
//
// $profile:Quest/quests.json   quest givers and quests (the VPP window «Quests» edits it; the file can be edited by hand
//                              too, with the server stopped)
// $profile:Quest/players/<Steam64>.json   progress of every player

const int QUEST_RPC = 77177001;
const int QUEST_MAX_ANSWERS = 8;     // answers in one dialog step (the action menu)

class QuestMsg
{
	// server -> client
	static const int NPCS = 1;          // quest givers (for the «Talk» action near an area)
	static const int DIALOG = 2;        // a dialog step: name, text, answers
	static const int DIALOG_CLOSE = 3;
	static const int ADMIN_DATA = 4;    // everything for the VPP window
	static const int ADMIN_MSG = 5;     // a status line for the VPP window
	// client -> server
	static const int TALK_ANSWER = 10;  // the answer picked in the dialog panel (index)
	static const int ADMIN_REQUEST = 20;
	static const int ADMIN_NPC_SAVE = 21;
	static const int ADMIN_NPC_DELETE = 22;
	static const int ADMIN_QUEST_SAVE = 23;
	static const int ADMIN_QUEST_DELETE = 24;
};

class QuestNpcKind
{
	static const int SURVIVOR = 0;      // a standing character
	static const int AREA = 1;          // just a place: «Talk» appears inside the radius
};

// The conversation of a quest giver is a tree of lines: he says Text, the player picks one of the Answers.
// An answer leads to another line (Next) and / or offers a quest (QuestId). A line with no answers ends the
// conversation: then the quests not tied to any answer, the quests to hand in and «До встречи» are shown.
class QuestAnswer
{
	string Text;                 // what the player says
	int Next;                    // the line the quest giver says next (0 = the conversation ends)
	int QuestId;                 // the quest offered after this answer (0 = none)
};

class QuestNode
{
	int Id;                      // 1 = the first line (the greeting)
	string Text;
	ref array<ref QuestAnswer> Answers = new array<ref QuestAnswer>();
};

// A quest giver.
class QuestNpc
{
	int Id;
	string Name = "Квестовик";
	int Kind;                            // QuestNpcKind
	string ClassName = "SurvivorM_Mirek";
	string Gear = "";                    // clothes and items on him, comma separated class names
	vector Pos;
	float Yaw;                           // where he looks, degrees (0 = north, 90 = east)
	float Height;                        // metres added to the height of Pos
	float Scale = 1;                     // size
	float Radius = 3;                    // AREA: the area; SURVIVOR: how close one must come to talk
	string Greeting = "Здравствуй, сталкер. Чего хотел?";
	ref array<string> Talk = new array<string>();   // the older linear talk ("answer | next line"): turned into Nodes on load
	ref array<ref QuestNode> Nodes = new array<ref QuestNode>();
	bool RepeatTalk;                     // true: the conversation starts from the beginning every time;
	                                     // false: once gone through, the quest giver goes straight to the quests
};

class QuestObjType
{
	static const int ITEM = 0;    // item ClassName Count [take]   - have so many in the inventory / hands
	static const int VISIT = 1;   // visit X Y Z Radius Name...    - come to a place (old form: visit X Z Radius Name)
	static const int KILL = 2;    // kill ClassName Count          - kill after taking the quest (ZombieBase, AnimalBase, SurvivorBase...)
	static const int TALK = 3;    // talk NpcId                    - talk to another quest giver
};

// one condition of a quest, parsed from a line of QuestDef.Objectives
class QuestObjective
{
	int Type = -1;
	string Cls;
	int Need = 1;
	bool Take;
	vector Pos;
	float Radius = 30;
	string Name;
	int NpcId;

	static QuestObjective Parse(string line)
	{
		array<string> w = QuestUtil.Words(line);
		if (w.Count() == 0)
			return null;
		QuestObjective o = new QuestObjective();
		string kind = w[0];
		kind.ToLower();
		if (kind == "item" && w.Count() >= 2 && w.Count() <= 4)
		{
			o.Type = QuestObjType.ITEM;
			o.Cls = w[1];
			if (w.Count() >= 3)
			{
				o.Need = QuestUtil.PositiveInt(w[2]);
				if (o.Need < 1)
					return null;
			}
			if (w.Count() >= 4)
			{
				string take = w[3];
				take.ToLower();
				o.Take = take == "take" || take == "забрать";
				if (!o.Take)
					return null;
			}
			return o;
		}
		if (kind == "visit" && w.Count() >= 3)
		{
			// the numbers after visit: X Y Z Radius (as VPP shows a position), or the older X Z Radius
			int nums = 0;
			while (1 + nums < w.Count() && nums < 4 && QuestUtil.IsNumber(w[1 + nums]))
				nums++;
			if (nums < 2)
				return null;
			o.Type = QuestObjType.VISIT;
			int nameFrom = 1 + nums;
			if (nums == 4)
			{
				o.Pos = Vector(w[1].ToFloat(), w[2].ToFloat(), w[3].ToFloat());
				o.Radius = Math.Max(5, w[4].ToFloat());
			}
			else
			{
				o.Pos = Vector(w[1].ToFloat(), 0, w[2].ToFloat());
				if (nums == 3)
					o.Radius = Math.Max(5, w[3].ToFloat());
			}
			o.Name = QuestUtil.Rest(w, nameFrom);
			if (o.Name == "")
				o.Name = "точка " + Math.Round(o.Pos[0]) + ", " + Math.Round(o.Pos[2]);
			return o;
		}
		if (kind == "kill" && w.Count() >= 2 && w.Count() <= 3)
		{
			o.Type = QuestObjType.KILL;
			o.Cls = w[1];
			if (w.Count() >= 3)
			{
				o.Need = QuestUtil.PositiveInt(w[2]);
				if (o.Need < 1)
					return null;
			}
			return o;
		}
		if (kind == "talk" && w.Count() >= 2)
		{
			o.Type = QuestObjType.TALK;
			o.NpcId = QuestUtil.PositiveInt(w[1]);
			if (o.NpcId < 1)
				return null;
			return o;
		}
		return null;
	}
};

class QuestRewardType
{
	static const int ITEM = 0;    // item ClassName Count
	static const int INFO = 1;    // info text...
};

class QuestReward
{
	int Type = -1;
	string Cls;
	int Count = 1;
	string Text;

	static QuestReward Parse(string line)
	{
		array<string> w = QuestUtil.Words(line);
		if (w.Count() < 2)
			return null;
		QuestReward r = new QuestReward();
		string kind = w[0];
		kind.ToLower();
		if (kind == "item" && w.Count() <= 3)
		{
			r.Type = QuestRewardType.ITEM;
			r.Cls = w[1];
			if (w.Count() >= 3)
			{
				r.Count = QuestUtil.PositiveInt(w[2]);
				if (r.Count < 1)
					return null;
			}
			return r;
		}
		if (kind == "info")
		{
			r.Type = QuestRewardType.INFO;
			r.Text = QuestUtil.Rest(w, 1);
			return r;
		}
		return null;
	}
};

// A quest.
class QuestDef
{
	int Id;
	int NpcId;                           // who gives it and takes it back
	string Title = "Новое задание";
	string Ask = "Есть для меня работа?";               // what the player says to ask for it
	string Offer = "Есть одно дело.";                    // the quest giver explains the job
	string Accept = "Договорились. Жду.";                // ... when the player takes it
	string Progress = "Ещё не всё сделано, возвращайся, когда закончишь.";
	string Done = "Отлично, держи награду.";
	int Requires;                        // a quest that must be done first (0 = none): chains
	bool Repeatable;
	ref array<string> Objectives = new array<string>();
	ref array<string> Rewards = new array<string>();
};

class QuestDB
{
	int Version = 1;
	int NextNpcId = 1;
	int NextQuestId = 1;
	ref array<ref QuestNpc> Npcs = new array<ref QuestNpc>();
	ref array<ref QuestDef> Quests = new array<ref QuestDef>();
};

// progress of one taken quest
class QuestActive
{
	int QuestId;
	ref array<int> Count = new array<int>();   // per objective
	bool Ready;                                  // all conditions met (the player was told)
};

class QuestPlayer
{
	int Version = 1;
	ref array<ref QuestActive> Active = new array<ref QuestActive>();
	ref array<int> Done = new array<int>();      // finished quests (a repeatable one is in it once)
	ref array<int> Talked = new array<int>();    // quest givers whose conversation the player went through
};

class QuestUtil
{
	static QuestNode FindNode(QuestNpc n, int id)
	{
		foreach (QuestNode node : n.Nodes)
		{
			if (node.Id == id)
				return node;
		}
		return null;
	}

	// the first line: id 1, or the first one in the list
	static QuestNode FirstNode(QuestNpc n)
	{
		QuestNode first = FindNode(n, 1);
		if (!first && n.Nodes.Count() > 0)
			first = n.Nodes[0];
		return first;
	}

	static int NextNodeId(QuestNpc n)
	{
		int top = 0;
		foreach (QuestNode node : n.Nodes)
			top = Math.Max(top, node.Id);
		return top + 1;
	}

	// is the quest offered by some answer of this quest giver?
	static bool QuestInTree(QuestNpc n, int questId)
	{
		foreach (QuestNode node : n.Nodes)
		{
			foreach (QuestAnswer a : node.Answers)
			{
				if (a.QuestId == questId)
					return true;
			}
		}
		return false;
	}

	// the older linear talk -> lines: greeting, then each "answer | next line" is one step
	static void MakeNodes(QuestNpc n)
	{
		if (!n.Nodes)
			n.Nodes = new array<ref QuestNode>();
		if (!n.Talk)
			n.Talk = new array<string>();
		if (n.Nodes.Count() > 0)
		{
			foreach (QuestNode fix : n.Nodes)
			{
				if (!fix.Answers)
					fix.Answers = new array<ref QuestAnswer>();
			}
			return;
		}
		QuestNode current = new QuestNode();
		current.Id = 1;
		current.Text = n.Greeting;
		n.Nodes.Insert(current);
		foreach (string line : n.Talk)
		{
			string question;
			string answer;
			SplitTalk(line, question, answer);
			QuestNode nextLine = new QuestNode();
			nextLine.Id = n.Nodes.Count() + 1;
			nextLine.Text = answer;
			QuestAnswer step = new QuestAnswer();
			step.Text = question;
			step.Next = nextLine.Id;
			current.Answers.Insert(step);
			n.Nodes.Insert(nextLine);
			current = nextLine;
		}
		n.Talk.Clear();
	}

	// words split by spaces / tabs, empty ones dropped
	static array<string> Words(string line)
	{
		line.Replace("\t", " ");
		array<string> raw = new array<string>();
		line.Split(" ", raw);
		array<string> words = new array<string>();
		foreach (string w : raw)
		{
			w.TrimInPlace();
			if (w != "")
				words.Insert(w);
		}
		return words;
	}

	static int PositiveInt(string word)
	{
		string digits = "0123456789";
		int value = 0;
		for (int i = 0; i < word.Length(); i++)
		{
			int digit = digits.IndexOf(word.Get(i));
			if (digit < 0 || value > (2147483647 - digit) / 10)
				return 0;
			value = value * 10 + digit;
		}
		return value;
	}

	// "12", "-3.5", "4012,7"
	static bool IsNumber(string word)
	{
		if (word == "")
			return false;
		string digits = "0123456789.,-";
		bool any = false;
		for (int i = 0; i < word.Length(); i++)
		{
			string c = word.Get(i);
			if (digits.IndexOf(c) < 0)
				return false;
			if (c != "." && c != "," && c != "-")
				any = true;
		}
		return any;
	}

	static string Rest(array<string> words, int from)
	{
		string s = "";
		for (int i = from; i < words.Count(); i++)
		{
			if (s != "")
				s += " ";
			s += words[i];
		}
		return s;
	}

	// "question | answer"
	static void SplitTalk(string line, out string question, out string answer)
	{
		int bar = line.IndexOf("|");
		if (bar < 0)
		{
			question = line.Trim();
			answer = "";
			return;
		}
		question = line.Substring(0, bar);
		question.TrimInPlace();
		answer = line.Substring(bar + 1, line.Length() - bar - 1);
		answer.TrimInPlace();
	}

	// "a, b; c" -> [a, b, c]
	static array<string> List(string text)
	{
		text.Replace(";", ",");
		array<string> raw = new array<string>();
		text.Split(",", raw);
		array<string> list = new array<string>();
		foreach (string item : raw)
		{
			item.TrimInPlace();
			if (item != "")
				list.Insert(item);
		}
		return list;
	}

	static string ReadFile(string path)
	{
		string all = "";
		FileHandle file = OpenFile(path, FileMode.READ);
		if (!file)
			return all;
		string line;
		while (FGets(file, line) >= 0)
			all += line + "\n";
		CloseFile(file);
		return all;
	}

	// ---------------------------------------------------------------- network (field by field: no long strings)

	// DayZ breaks long strings in an RPC: a text goes as pieces of ~300 bytes, each cut right after an ASCII
	// separator, so a cut never lands inside a Cyrillic letter (2 bytes in UTF-8)
	static array<string> Chunks(string text, int size = 300)
	{
		array<string> parts = new array<string>();
		int len = text.Length();
		int start = 0;
		array<string> seps = {" ", ",", ".", "\n", "|"};
		while (start < len)
		{
			int cut = start + size;
			if (cut >= len)
			{
				cut = len;
			}
			else
			{
				int best = -1;
				foreach (string sep : seps)
				{
					int at = text.IndexOfFrom(cut, sep);
					if (at >= 0 && (best < 0 || at < best))
						best = at;
				}
				if (best < 0)
					cut = len;
				else
					cut = best + 1;
			}
			parts.Insert(text.Substring(start, cut - start));
			start = cut;
		}
		return parts;
	}

	static void WriteText(ParamsWriteContext ctx, string text)
	{
		ctx.Write(Chunks(text));
	}

	static bool ReadText(ParamsReadContext ctx, out string text)
	{
		array<string> parts = new array<string>();
		if (!ctx.Read(parts))
			return false;
		text = "";
		foreach (string part : parts)
			text += part;
		return true;
	}

	static void WriteNpc(ParamsWriteContext ctx, QuestNpc n)
	{
		ctx.Write(n.Id);
		ctx.Write(n.Name);
		ctx.Write(n.Kind);
		ctx.Write(n.ClassName);
		ctx.Write(n.Gear);
		ctx.Write(n.Pos);
		ctx.Write(n.Yaw);
		ctx.Write(n.Height);
		ctx.Write(n.Scale);
		ctx.Write(n.Radius);
		WriteText(ctx, n.Greeting);
		ctx.Write(n.RepeatTalk);
		ctx.Write(n.Nodes.Count());
		foreach (QuestNode node : n.Nodes)
		{
			ctx.Write(node.Id);
			WriteText(ctx, node.Text);
			ctx.Write(node.Answers.Count());
			foreach (QuestAnswer a : node.Answers)
			{
				WriteText(ctx, a.Text);
				ctx.Write(a.Next);
				ctx.Write(a.QuestId);
			}
		}
	}

	static QuestNpc ReadNpc(ParamsReadContext ctx)
	{
		QuestNpc n = new QuestNpc();
		if (!ctx.Read(n.Id) || !ctx.Read(n.Name) || !ctx.Read(n.Kind) || !ctx.Read(n.ClassName) || !ctx.Read(n.Gear))
			return null;
		if (!ctx.Read(n.Pos) || !ctx.Read(n.Yaw) || !ctx.Read(n.Height) || !ctx.Read(n.Scale) || !ctx.Read(n.Radius))
			return null;
		if (!ReadText(ctx, n.Greeting) || !ctx.Read(n.RepeatTalk))
			return null;
		int nodeCount;
		if (!ctx.Read(nodeCount) || nodeCount < 0 || nodeCount > 500)
			return null;
		for (int i = 0; i < nodeCount; i++)
		{
			QuestNode node = new QuestNode();
			int answerCount;
			if (!ctx.Read(node.Id) || !ReadText(ctx, node.Text) || !ctx.Read(answerCount) || answerCount < 0 || answerCount > 50)
				return null;
			for (int k = 0; k < answerCount; k++)
			{
				QuestAnswer a = new QuestAnswer();
				if (!ReadText(ctx, a.Text) || !ctx.Read(a.Next) || !ctx.Read(a.QuestId))
					return null;
				node.Answers.Insert(a);
			}
			n.Nodes.Insert(node);
		}
		return n;
	}

	static void WriteQuest(ParamsWriteContext ctx, QuestDef q)
	{
		ctx.Write(q.Id);
		ctx.Write(q.NpcId);
		ctx.Write(q.Title);
		ctx.Write(q.Ask);
		WriteText(ctx, q.Offer);
		WriteText(ctx, q.Accept);
		WriteText(ctx, q.Progress);
		WriteText(ctx, q.Done);
		ctx.Write(q.Requires);
		ctx.Write(q.Repeatable);
		ctx.Write(q.Objectives);
		ctx.Write(q.Rewards);
	}

	static QuestDef ReadQuest(ParamsReadContext ctx)
	{
		QuestDef q = new QuestDef();
		if (!ctx.Read(q.Id) || !ctx.Read(q.NpcId) || !ctx.Read(q.Title) || !ctx.Read(q.Ask) || !ReadText(ctx, q.Offer))
			return null;
		if (!ReadText(ctx, q.Accept) || !ReadText(ctx, q.Progress) || !ReadText(ctx, q.Done) || !ctx.Read(q.Requires) || !ctx.Read(q.Repeatable))
			return null;
		if (!ctx.Read(q.Objectives) || !ctx.Read(q.Rewards))
			return null;
		return q;
	}
};

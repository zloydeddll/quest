class CfgPatches
{
	class Quest
	{
		units[] = {};
		weapons[] = {};
		requiredVersion = 0.1;
		// VPPAdminTools: the admin window and its permissions. KPK is optional (#ifdef KPK)
		requiredAddons[] = {"DZ_Data", "DZ_Scripts", "DZ_Characters", "DZM_VPPAdminToolsScripts"};
	};
};

class CfgMods
{
	class Quest
	{
		dir = "Quest";
		name = "Quest";
		credits = "";
		author = "ZloyDed.dll";
		authorID = "0";
		version = "0.1.0";
		extra = 0;
		type = "mod";
		hideName = 1;
		hidePicture = 1;
		picture = "";
		action = "";
		dependencies[] = {"Game", "World", "Mission"};
		defines[] = {"QUEST"};

		class defs
		{
			class gameScriptModule
			{
				value = "";
				files[] = {"Quest/scripts/3_Game"};
			};
			class worldScriptModule
			{
				value = "";
				files[] = {"Quest/scripts/4_World"};
			};
			class missionScriptModule
			{
				value = "";
				files[] = {"Quest/scripts/5_Mission"};
			};
		};
	};
};

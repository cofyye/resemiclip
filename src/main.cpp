#include "precompiled.h"

cvar_t cv_resemiclip_version = { "resemiclip_version", Plugin_info.version, FCVAR_SERVER | FCVAR_EXTDLL, 0, nullptr };
CGamePlayer g_Players[MAX_CLIENTS];
CConfig g_Config;
CGameData g_GameData;
CBaseEntity *g_pVirtualGrenade;
bool bInitialized = false;
bool bActivated = false;

// the player a line of a flash is drawn to, null outside of these lines
CGamePlayer *g_pFlashHost = nullptr;

// what a line of a player is for, when ShouldCollide is asked about one
enum
{
	LINE_PUSH,	// between the commands of the players: can a door, a lift or a train move him?
	LINE_LOOK,	// in his command, before he moves: whose name does he see?
	LINE_SHOT,	// in his command, after he moved: a shot, a knife, the use key
};

int g_iLine = LINE_PUSH;

struct {
	const char *classname;
	CBaseEntity *&ptr;
}

g_RegVirtualTable[] = {
	{ "grenade", g_pVirtualGrenade }
};

int OnMetaAttach()
{
	Load_Config();

	g_engfuncs.pfnCvar_RegisterVariable(&cv_resemiclip_version);

	REG_SVR_COMMAND("semiclip_option", SVR_SemiclipOption);

	return TRUE;
}

void OnMetaDetach()
{
	StopSemiclip();

	g_ReGameHookchains->InstallGameRules()->unregisterHook(&InstallGameRules);
	g_ReGameHookchains->RadiusFlash_TraceLine()->unregisterHook(&RadiusFlash_TraceLine);
	g_ReGameHookchains->CSGameRules_OnRoundFreezeEnd()->unregisterHook(&CSGameRules_OnRoundFreezeEnd);

	bActivated = false;
	bInitialized = false;
}

void CGameData::Init()
{
	SetStartEdict(INDEXENT(0));
}

inline void ClearAllClients()
{
	for (int i = 0; i < g_GameData.GetMaxClients(); i++)
	{
		CGamePlayer *pPlayer = PLAYER_FOR_NUM(i);

		if (!pPlayer) {
			continue;
		}

		pPlayer->Player_Clear();
	}
}

static bool g_bAsked = true;

static int NoteAsked(edict_t *pentTouched, edict_t *pentOther)
{
	g_bAsked = true;
	RETURN_META_VALUE(MRES_IGNORED, 0);
}

// Everything but walking goes by ShouldCollide. The engine never calls it when liblist.gam names the library of the game
// before Metamod, and nothing tells why shots, grenades, flashes, doors and lifts stop at a transparent teammate then.
// So this draws a line through a box at a spawn place and looks whether the engine asks
static void CheckShouldCollide()
{
	static const char *szSpawns[] = { "info_player_start", "info_player_deathmatch" };

	edict_t *pBox = CREATE_ENTITY();

	pBox->v.solid = SOLID_BBOX;
	SET_SIZE(pBox, Vector(-8, -8, -8), Vector(8, 8, 8));

	g_bAsked = false;
	g_pNewFunctionTable->pfnShouldCollide = NoteAsked;

	// a line that starts in a wall may end before the engine asks, so the first spawn place in the open decides
	TraceResult tr;
	tr.fStartSolid = TRUE;

	for (auto szSpawn : szSpawns)
	{
		edict_t *pSpot = nullptr;

		while (tr.fStartSolid && !FNullEnt(pSpot = FIND_ENTITY_BY_CLASSNAME(pSpot, szSpawn)))
		{
			SET_ORIGIN(pBox, pSpot->v.origin);
			TRACE_LINE(pSpot->v.origin - Vector(16, 0, 0), pSpot->v.origin + Vector(16, 0, 0), dont_ignore_monsters, nullptr, &tr);
		}
	}

	REMOVE_ENTITY(pBox);

	if (tr.fStartSolid) {
		g_bAsked = true;
	}

	Print_NotAsked();
}

void Print_NotAsked()
{
	if (!g_bAsked) {
		SEM_PRINT("[%s]: ERROR: transparent teammates stop shots, grenades, flashes, doors and lifts, because the engine does not ask this module. liblist.gam must have exactly one line gamedll_linux, the one of Metamod.", Plugin_info.logtag);
	}
}

void ServerActivate_Post(edict_t *pEdictList, int edictCount, int clientMax)
{
	bActivated = true;

	g_GameData.SetMaxClients(clientMax);
	g_GameData.SetMaxClientEdict(pEdictList + clientMax);
	g_GameData.SetStartEnt(pEdictList + 1);

	for (int i = 0; i < clientMax; i++)
	{
		CGamePlayer *pPlayer = PLAYER_FOR_NUM(i);

		if (!pPlayer) {
			continue;
		}

		pPlayer->Init(pEdictList, i);
	}

	for (auto& ent : g_RegVirtualTable)
	{
		edict_t *pEntity = CREATE_ENTITY();

		CALL_GAME_ENTITY(PLID, ent.classname, VARS(pEntity));

		if (pEntity->pvPrivateData) {
			ent.ptr = *(CBaseEntity **)pEntity->pvPrivateData;
		}

		REMOVE_ENTITY(pEntity);
	}

	CheckShouldCollide();
	Load_Config_Maps();

	SET_META_RESULT(MRES_IGNORED);
}

void ServerDeactivate_Post()
{
	if (bInitialized)
	{
		if (bActivated)
		{
			ClearAllClients();
		}

		bInitialized = false;
		bActivated = false;
	}

	SET_META_RESULT(MRES_IGNORED);
}

int DispatchSpawn(edict_t *pEntity)
{
	if (!bInitialized)
	{
		g_GameData.Init();

		bActivated = false;
		bInitialized = true;
	}

	RETURN_META_VALUE(MRES_IGNORED, META_RESULT_ORIG_RET(int));
}

void CGamePlayer::Init(edict_t *pEdictList, int index)
{
	this->m_iIndex = index + 1;
}

void CGamePlayer::Player_Clear()
{
	m_bDont = false;

	for (int i = 0; i <= g_GameData.GetMaxClients(); i++)
	{
		m_fDiff[i] = 0.0f;
		m_bCrouch[i] = false;
		m_bSolid[i] = false;
	}
}

// what the others noted about a player who leaves or starts anew goes as well
void CGamePlayer::Player_Forget()
{
	Player_Clear();

	for (int i = 0; i < g_GameData.GetMaxClients(); i++)
	{
		g_Players[i].m_fDiff[m_iIndex] = 0.0f;
		g_Players[i].m_bCrouch[m_iIndex] = false;
		g_Players[i].m_bSolid[m_iIndex] = false;
	}
}

void ClientDisconnect(edict_t *pEdict)
{
	if (bActivated)
	{
		CGamePlayer *pPlayer = PLAYER_FOR_EDICT(pEdict);

		if (pPlayer != nullptr)
		{
			pPlayer->Player_Forget();
		}
	}

	SET_META_RESULT(MRES_IGNORED);
}

int SV_CreatePacketEntities(IRehldsHook_SV_CreatePacketEntities *chain, sv_delta_t type, IGameClient *client, packet_entities_t *to, sizebuf_t *msg)
{
	edict_t *pHost = client->GetEdict();

	if (pHost->v.deadflag != DEAD_NO) {
		return chain->callNext(type, client, to, msg);
	}

	CGamePlayer *pObject = nullptr;
	CGamePlayer *pPlayer = PLAYER_FOR_EDICT(pHost);
	CBasePlayer *pl = (CBasePlayer *)GET_PRIVATE(pHost);

	for (int j = 0; j < to->num_entities; j++)
	{
		entity_state_t *state = to->entities + j;
		int ent = state->number;
		edict_t *pEnt = EDICT(ent);

		if (ent <= g_GameData.GetMaxClients())
		{
			if (pEnt->v.deadflag != DEAD_NO || pEnt == pHost) {
				continue;
			}

			pObject = PLAYER_FOR_EDICT(pEnt);

state_update:

			if (pPlayer->GetSolid(pObject->GetIndex()))
			{
				state->solid = SOLID_NOT;

				if (g_Config.GetTransparency())
				{
					state->rendermode = kRenderTransAlpha;
					state->renderamt = g_Config.GetEffects() ? clamp(pPlayer->GetDiff(pObject->GetIndex()), MIN_AMOUNT, 255.0f) : g_Config.GetTransparency();
				}
			}
		}
		else
		{
			if (pl && pl->m_iTeam == TERRORIST)
			{
				CGrenade *pGrenade = (CGrenade *)GET_PRIVATE(pEnt);

				if (pGrenade && *(CGrenade **)pGrenade == g_pVirtualGrenade && pGrenade->m_bIsC4)
				{
					state->solid = SOLID_NOT;
					continue;
				}
			}

			if (pEnt->v.aiment && pEnt->v.movetype == MOVETYPE_FOLLOW && pEnt->v.aiment != pHost && pEnt->v.rendermode == kRenderNormal)
			{
				int playerIndex = EDICT_NUM(pEnt->v.aiment);

				if (playerIndex >= 1 && playerIndex <= g_GameData.GetMaxClients())
				{
					pObject = PLAYER_FOR_EDICT(pEnt->v.aiment);
					goto state_update;
				}
			}
		}
	}

	return chain->callNext(type, client, to, msg);
}

void CBasePlayer_Spawn(IReGameHook_CBasePlayer_Spawn *chain, CBasePlayer *pthis)
{
	CGamePlayer *pPlayer = PLAYER_FOR_NUM(pthis->entindex() - 1);

	if (pPlayer != nullptr)
	{
		pPlayer->Player_Forget();
	}

	chain->callNext(pthis);
}

inline bool IsTeamAllowed(CBasePlayer *HostPlayer, CBasePlayer *EntPlayer)
{
	auto hostTeam = HostPlayer->m_iTeam;

	if (hostTeam == SPECTATOR || g_Config.GetTeam() == SC_TEAM_ALL)
		return true;

	if (g_Config.GetTeam() == SC_TEAM_TEAMMATE)
		return (CSGameRules()->PlayerRelationship(HostPlayer, EntPlayer) == GR_TEAMMATE);

	// SC_TEAM_T, SC_TEAM_CT
	return (hostTeam == g_Config.GetTeam() && EntPlayer->m_iTeam == g_Config.GetTeam());
}

// A standing player over a crouching one needs 68 units, two crouching ones 50: solid before that, neither of them could move
inline bool isOverlapped(playermove_t *pm, physent_t *pe)
{
	float hostBottom = pm->origin[2] + pm->_player_mins[pm->usehull][2];
	float hostTop = pm->origin[2] + pm->_player_maxs[pm->usehull][2];

	return hostBottom < pe->origin[2] + pe->maxs[2] && pe->origin[2] + pe->mins[2] < hostTop;
}

inline bool allowDontSolid(playermove_t *pm, edict_t *pHost, int host, int j)
{
	pHost = EDICT(host);

	CBasePlayer *HostPlayer = (CBasePlayer *)CBaseEntity::Instance(pHost);

	if (!HostPlayer || !HostPlayer->IsPlayer()) {
		return false;
	}

	int ent = pm->physents[j].player;
	edict_t *pEntity = EDICT(ent);
	CBasePlayer *EntPlayer = (CBasePlayer *)CBaseEntity::Instance(pEntity);

	if (!EntPlayer || !EntPlayer->IsPlayer()) {
		return false;
	}

	CGamePlayer *pPlayer = PLAYER_FOR_NUM(host - 1);
	CGamePlayer *pObject = PLAYER_FOR_NUM(ent - 1);
	entvars_t *pevHost = &(pHost->v);
	entvars_t *pevEnt = &(pEntity->v);
	// While a player moves, the edicts of the others stand where he saw them (lag compensation).
	// He collides with them where they are now, and that is what pm holds.
	Vector hostOrigin = pm->origin;
	Vector entOrigin = pm->physents[j].origin;
	int IndexObject = pObject->GetIndex();
	int hostTeamId = HostPlayer->m_iTeam;
	int entTeamId = EntPlayer->m_iTeam;

	*pPlayer->GetDiff(pObject) = GET_DISTANCE(hostOrigin, entOrigin);
	*pPlayer->GetSolid(pObject) =
		(
			(g_Config.GetEffects() || *pPlayer->GetDiff(pObject) < g_Config.GetDistance()) && IsTeamAllowed(HostPlayer, EntPlayer) && !pObject->GetDont()
		);

	if (g_Config.GetCrouch() && pPlayer->GetSolid(IndexObject))
	{
		int IndexPlayer = pPlayer->GetIndex();
		float fDiff = abs(hostOrigin.z - entOrigin.z);

		if (fDiff < FLOAT_CROUCH
			&& pPlayer->GetCrouch(IndexObject)
			&& pObject->GetCrouch(IndexPlayer))
		{
			*pPlayer->GetCrouch(pObject) = false;
			*pObject->GetCrouch(pPlayer) = false;
		}

		if (fDiff >= FLOAT_CROUCH
			&& !pPlayer->GetCrouch(IndexObject)
			&& pevHost->button & IN_DUCK
			&& (pevEnt->button & IN_DUCK
			|| pevEnt->flags & FL_DUCKING))
		{
			*pPlayer->GetCrouch(pObject) = true;
			*pObject->GetCrouch(pPlayer) = true;
			return *pPlayer->GetSolid(pObject) = isOverlapped(pm, &pm->physents[j]);
		}
		else if ((pPlayer->GetCrouch(IndexObject)
				|| pObject->GetCrouch(IndexPlayer))
				&& (pevHost->groundentity == pEntity
				|| pevEnt->groundentity == pHost
				|| fDiff >= FLOAT_CROUCH))
		{
			return *pPlayer->GetSolid(pObject) = isOverlapped(pm, &pm->physents[j]);
		}
	}

	return pPlayer->GetSolid(IndexObject);
}

void PM_Move(playermove_t *pm, int server)
{
	if (pm->deadflag != DEAD_NO || pm->dead || pm->spectator) {
		RETURN_META(MRES_IGNORED);
	}

	int j, host, numphyspl = 0, numphysent = -1;
	host = pm->player_index + 1;

	edict_t *pHost = EDICT(host);
	CBasePlayer *pCBasePlayer = (CBasePlayer *)CBaseEntity::Instance(pHost);

	if (pCBasePlayer && pCBasePlayer->IsPlayer() && pCBasePlayer->m_iTeam == TERRORIST)
	{
		// to changes mins / maxs c4 from physents
		for (int i = 0; i < pm->numphysent; ++i)
		{
			CBaseEntity *pEntity = (CBaseEntity *)GET_PRIVATE(EDICT(pm->physents[i].info));
			CGrenade *pGrenade = (CGrenade *)pEntity;

			if (!pGrenade || *(CGrenade **)pGrenade != g_pVirtualGrenade || !pGrenade->m_bIsC4) {
				continue;
			}

			pm->physents[i].maxs = {};
			pm->physents[i].mins = {};

			// it found
			break;
		}
	}

	// pm holds only who is near: what was true about somebody who is far away or dead by now must not stay
	PLAYER_FOR_NUM(host - 1)->ClearSolid();

	for (j = 0; j < pm->numphysent; ++j)
	{
		if (pm->physents[++numphysent].player && ++numphyspl) {
			break;
		}
	}

	if (!numphyspl)
	{
		CGamePlayer *HostPlayer = PLAYER_FOR_NUM(host - 1);

		if (HostPlayer != nullptr)
		{
			HostPlayer->Player_Clear();
		}
	}

	for (j = numphysent; j < pm->numphysent; ++j)
	{
		if (!pm->physents[j].player || !allowDontSolid(pm, pHost, host, j))
		{
			pm->physents[numphysent++] = pm->physents[j];
		}
	}

	if (g_Config.GetTime() && gpGlobals->time > g_Config.GetCount())
	{
		if (!pCBasePlayer || !pCBasePlayer->IsPlayer())
		{
			pm->numphysent = numphysent;
			RETURN_META(MRES_IGNORED);
		}

		bool bCollide = false;
		bool needSolid = false;
		int hostTeamId = pCBasePlayer->m_iTeam;
		Vector hostOrigin = pHost->v.origin;
		CGamePlayer *pPlayer = PLAYER_FOR_NUM(host - 1);
		edict_t *pEntity;

		for (pEntity = g_GameData.GetStartEnt(), j = 1; pEntity <= g_GameData.GetMaxClientEdict(); pEntity++, j++)
		{
			if (!pEntity->pvPrivateData) {
				continue;
			}

			CGamePlayer *pObject = PLAYER_FOR_NUM(j - 1);

			if (pObject->GetDont()) {
				continue;
			}

			entvars_t *e = &(pEntity->v);

			if (e->deadflag != DEAD_NO || e->health <= 0.0) {
				continue;
			}

			if (!bCollide && j != host && GET_COLLIDE(hostOrigin, e->origin))
			{
				CBasePlayer *EntPlayer = (CBasePlayer *)CBaseEntity::Instance(pEntity);

				if (!EntPlayer || !EntPlayer->IsPlayer()) {
					continue;
				}

				if (IsTeamAllowed(pCBasePlayer, EntPlayer))
				{
					bCollide = true;
				}
			}

			needSolid = true;

			if (bCollide && needSolid) {
				break;
			}
		}

		if (!numphyspl || !bCollide) {
			pPlayer->SetDont(true);
		}

		if (!needSolid) {
			StopSemiclip();
		}
	}

	pm->numphysent = numphysent;

	RETURN_META(MRES_IGNORED);
}

void RadiusFlash_TraceLine(IReGameHook_RadiusFlash_TraceLine *chain, CBasePlayer *pPlayer, entvars_t *pevInflictor, entvars_t *pevAttacker, Vector& vecSrc, Vector& vecSpot, TraceResult *ptr)
{
	// ShouldCollide leaves out of this line everybody the player passes through
	g_pFlashHost = PLAYER_FOR_EDICT(pPlayer->edict());

	chain->callNext(pPlayer, pevInflictor, pevAttacker, vecSrc, vecSpot, ptr);

	g_pFlashHost = nullptr;
}

void CSGameRules_OnRoundFreezeEnd(IReGameHook_CSGameRules_OnRoundFreezeEnd *chain)
{
	chain->callNext();

	ClearAllClients();
	StartSemiclip();
}

void SVR_SemiclipOption()
{
	if (CMD_ARGC() < 3)
	{
		Print_Settings();
		return;
	}

	const char *argv = CMD_ARGV(1);
	const char *value = CMD_ARGV(2);

	if (*value == '\0') {
		return;
	}

	if (!g_Config.Parse_Settings(argv, value))
	{
		Print_Settings();
		return;
	}

	// every other option is read where it is used
	if (strcasecmp(argv, "semiclip") && strcasecmp(argv, "time")) {
		return;
	}

	ClearAllClients();
	UpdateHooks();

	// with a time the players pass through each other from the end of the freeze time on; typed during a round, it runs from now
	if (g_Config.GetEnable() && g_Config.GetTime()) {
		StartSemiclip();
	}
}

// sets the hooks that the settings need, at every map start and after semiclip_option
void UpdateHooks()
{
	StopSemiclip();

	g_ReGameHookchains->CSGameRules_OnRoundFreezeEnd()->unregisterHook(&CSGameRules_OnRoundFreezeEnd);
	g_ReGameHookchains->RadiusFlash_TraceLine()->unregisterHook(&RadiusFlash_TraceLine);

	if (!g_Config.GetEnable()) {
		return;
	}

	g_ReGameHookchains->RadiusFlash_TraceLine()->registerHook(&RadiusFlash_TraceLine, HC_PRIORITY_HIGH);

	if (g_Config.GetTime()) {
		g_ReGameHookchains->CSGameRules_OnRoundFreezeEnd()->registerHook(&CSGameRules_OnRoundFreezeEnd, HC_PRIORITY_DEFAULT + 1);
	}
	else {
		StartSemiclip();
	}
}

// from now on the players pass through each other
void StartSemiclip()
{
	// ReGameDLL ends the server when a hook is registered twice
	StopSemiclip();

	g_RehldsHookchains->SV_CreatePacketEntities()->registerHook(&SV_CreatePacketEntities, HC_PRIORITY_HIGH);
	g_ReGameHookchains->CBasePlayer_Spawn()->registerHook(&CBasePlayer_Spawn, HC_PRIORITY_DEFAULT + 1);

	g_pFunctionTable->pfnPM_Move = PM_Move;
	g_pNewFunctionTable->pfnShouldCollide = ShouldCollide;

	g_Config.SetCount(gpGlobals->time + g_Config.GetTime());
}

void StopSemiclip()
{
	g_RehldsHookchains->SV_CreatePacketEntities()->unregisterHook(&SV_CreatePacketEntities);
	g_ReGameHookchains->CBasePlayer_Spawn()->unregisterHook(&CBasePlayer_Spawn);

	g_pFunctionTable->pfnPM_Move = nullptr;
	g_pNewFunctionTable->pfnShouldCollide = nullptr;
}

inline bool IsPlayerNum(int index)
{
	return index >= 1 && index <= g_GameData.GetMaxClients();
}

void PlayerPreThink(edict_t *pEdict)
{
	g_iLine = LINE_LOOK;
	SET_META_RESULT(MRES_IGNORED);
}

void PlayerPostThink(edict_t *pEdict)
{
	g_iLine = LINE_SHOT;
	SET_META_RESULT(MRES_IGNORED);
}

void PlayerPostThink_Post(edict_t *pEdict)
{
	g_iLine = LINE_PUSH;
	SET_META_RESULT(MRES_IGNORED);
}

// are the middles of two players closer than flSide on x and y, with no more than flGap between the head of one and the feet of the other?
inline bool IsNear(const entvars_t &a, const entvars_t &b, float flSide, float flGap = 0.0f)
{
	return fabs(a.origin.x - b.origin.x) < flSide
		&& fabs(a.origin.y - b.origin.y) < flSide
		&& a.absmin.z - flGap < b.absmax.z && a.absmax.z + flGap > b.absmin.z;
}

// is a teammate whom the player passes through also out of the way of this line of the player?
inline bool IsOutOfTheWay(edict_t *pentMate, edict_t *pentPlayer)
{
	// two bodies touch at 34 units; the rest is room for what a door, a lift or a train moves one of them in a frame
	if (g_iLine == LINE_PUSH) {
		return IsNear(pentMate->v, pentPlayer->v, 32.0f + 16.0f, 16.0f);
	}

	// one who stands around the eyes of the player is not the one he looks at
	if (g_iLine == LINE_LOOK) {
		return IsNear(pentMate->v, pentPlayer->v, 16.0f);
	}

	CBasePlayer *pMate = (CBasePlayer *)GET_PRIVATE(pentMate);
	CBasePlayer *pPlayer = (CBasePlayer *)GET_PRIVATE(pentPlayer);

	if (!pMate || !pPlayer) {
		return false;
	}

	if (g_Config.GetPenetFire() && !CSGameRules()->FPlayerCanTakeDamage(pMate, pPlayer)) {
		return true;
	}

	// otherwise only the one whom the shot starts in; the blow of a knife is as wide as a player
	bool bKnife = pPlayer->m_pActiveItem && pPlayer->m_pActiveItem->m_iId == WEAPON_KNIFE;

	return IsNear(pentMate->v, pentPlayer->v, bKnife ? 32.0f : 16.0f)
		&& CSGameRules()->PlayerRelationship(pPlayer, pMate) == GR_TEAMMATE;
}

int ShouldCollide(edict_t *pentTouched, edict_t *pentOther)
{
	int touched = EDICT_NUM(pentTouched);

	if (!IsPlayerNum(touched)) {
		RETURN_META_VALUE(MRES_IGNORED, 0);
	}

	bool bPass = false;

	if (g_pFlashHost)
	{
		bPass = g_pFlashHost->GetSolid(touched);
	}
	else if (pentOther && IsPlayerNum(EDICT_NUM(pentOther)))
	{
		bPass = PLAYER_FOR_EDICT(pentOther)->GetSolid(touched) && IsOutOfTheWay(pentTouched, pentOther);
	}
	else if (pentOther && pentOther->v.owner)
	{
		CGrenade *pGrenade = (CGrenade *)GET_PRIVATE(pentOther);

		if (pGrenade && *(CGrenade **)pGrenade == g_pVirtualGrenade)
		{
			CBasePlayer *pTouched = (CBasePlayer *)GET_PRIVATE(pentTouched);
			int owner = EDICT_NUM(pentOther->v.owner);

			bPass = (pGrenade->m_bIsC4 && pTouched && pTouched->m_iTeam == TERRORIST)
				|| (IsPlayerNum(owner) && PLAYER_FOR_NUM(owner - 1)->GetSolid(touched));
		}
	}

	if (bPass) {
		RETURN_META_VALUE(MRES_SUPERCEDE, 0);
	}

	RETURN_META_VALUE(MRES_IGNORED, 0);
}

/***
*
*	Copyright (c) 1996-2001, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   This source code contains proprietary and confidential information of
*   Valve LLC and its suppliers.  Access to this code is restricted to
*   persons who have executed a written SDK license with Valve.  Any access,
*   use or distribution of this code by or to any unlicensed person is illegal.
*
****/
//=========================================================
// rat - environmental monster
//=========================================================

#include	"extdll.h"
#include	"util.h"
#include	"cbase.h"
#include	"monsters.h"
#include	"schedule.h"
#include "movewith.h"

/* old rat

class CRat : public CBaseMonster
{
public:
	void Spawn() override;
	void Precache() override;
	void SetYawSpeed() override;
	int  Classify () override;
};
LINK_ENTITY_TO_CLASS( monster_rat, CRat );

//=========================================================
// Classify - indicates this monster's place in the 
// relationship table.
//=========================================================
int	CRat :: Classify ()
{
	return m_iClass?m_iClass:CLASS_INSECT; //LRC- maybe someone needs to give them a basic biology lesson...
}

//=========================================================
// SetYawSpeed - allows each sequence to have a different
// turn rate associated with it.
//=========================================================
void CRat :: SetYawSpeed ()
{
	int ys;

	switch ( m_Activity )
	{
	case ACT_IDLE:
	default:
		ys = 45;
		break;
	}

	pev->yaw_speed = ys;
}

//=========================================================
// Spawn
//=========================================================
void CRat :: Spawn()
{
	Precache( );

	if (pev->model)
		SET_MODEL(ENT(pev), STRING(pev->model)); //LRC
	else
		SET_MODEL(ENT(pev), "models/bigrat.mdl");
	UTIL_SetSize( pev, Vector( 0, 0, 0 ), Vector( 0, 0, 0 ) );

	m_fCanBleed = FALSE;

	pev->solid			= SOLID_SLIDEBOX;
	pev->movetype		= MOVETYPE_STEP;
	m_bloodColor		= BLOOD_COLOR_RED;
	pev->health			= 8;
	pev->view_ofs		= Vector ( 0, 0, 6 );// position of the eyes relative to monster's origin.
	m_flFieldOfView		= 0.5;// indicates the width of this monster's forward view cone ( as a dotproduct result )
	m_MonsterState		= MONSTERSTATE_NONE;

	m_iLFlags |= LF_BURNING_IMMUNE; // Aynekko

	MonsterInit();
}

//=========================================================
// Precache - precaches all resources this monster needs
//=========================================================
void CRat :: Precache()
{
	if (pev->model)
		PRECACHE_MODEL((char*)STRING(pev->model)); //LRC
	else
		PRECACHE_MODEL("models/bigrat.mdl");
}	
*/

// new rat - copypasted and edited from roach
#include	"soundent.h"
#include	"decals.h"

#define RAT_IDLE                    0
#define RAT_BORED                   1
#define RAT_SCARED_BY_ENT            2
#define RAT_SCARED_BY_LIGHT          3
#define RAT_SMELL_FOOD               4
#define RAT_EAT                     5
#define RAT_SCARED_BY_PLAYER         6

// Player proximity at which the rat starts fleeing (GoldSrc units).
#define RAT_PLAYER_FEAR_DISTANCE     256

//=========================================================
// Monster's Anim Events Go Here
//=========================================================
class CRat : public CBaseMonster
{
public:
	void Spawn() override;
	void Precache() override;
	void SetYawSpeed() override;
	void EXPORT MonsterThink() override;
	void Move( float flInterval ) override;
	void PickNewDest( int iCondition );
	void PickFleeDest( CBaseEntity *pThreat );
	CBaseEntity *FindPlayerInRange( float flDistance );
	void EXPORT Touch( CBaseEntity *pOther ) override;
	void Killed( entvars_t *pevAttacker, int iGib ) override;

	float m_flLastLightLevel;
	float m_flNextSmellTime;
	BOOL m_fDeathAnimationFinished;
	int Classify() override;
	void Look( int iDistance ) override;
	int ISoundMask() override;

	BOOL m_fLightHacked;
	BOOL m_fDying;
	int m_iMode;
};

LINK_ENTITY_TO_CLASS( monster_rat, CRat );

//=========================================================
// ISoundMask - returns a bit mask indicating which types
// of sounds this monster regards.
//=========================================================
int CRat::ISoundMask()
{
	return bits_SOUND_CARCASS | bits_SOUND_MEAT;
}

//=========================================================
// Classify - indicates this monster's place in the
// relationship table.
//=========================================================
int CRat::Classify()
{
	return m_iClass ? m_iClass : CLASS_INSECT;
}

//=========================================================
// FindPlayerInRange - find a living player close enough to scare the rat.
//=========================================================
CBaseEntity *CRat::FindPlayerInRange( float flDistance )
{
	CBaseEntity *pEntity = nullptr;

	while( (pEntity = UTIL_FindEntityInSphere( pEntity, pev->origin, flDistance )) != nullptr )
	{
		if( pEntity->IsPlayer() &&
			!FBitSet( pEntity->pev->flags, FL_NOTARGET ) &&
			pEntity->pev->health > 0 )
		{
			return pEntity;
		}
	}

	return nullptr;
}

//=========================================================
// PickFleeDest - choose a destination away from the player.
//=========================================================
void CRat::PickFleeDest( CBaseEntity *pThreat )
{
	Vector vecAway;
	Vector vecDest;
	float flDist;
	float flLength;

	if( !pThreat )
		return;

	m_iMode = RAT_SCARED_BY_PLAYER;

	vecAway = pev->origin - pThreat->pev->origin;
	vecAway.z = 0;

	flLength = vecAway.Length2D();
	if( flLength < 1.0f )
	{
		// If the player is almost exactly on top of the rat, pick a fallback direction.
		vecAway.x = RANDOM_FLOAT( -1, 1 );
		vecAway.y = RANDOM_FLOAT( -1, 1 );
		flLength = vecAway.Length2D();
	}

	if( flLength > 0.0f )
		vecAway = vecAway / flLength;

	flDist = 256 + RANDOM_LONG( 0, 255 );
	vecDest = pev->origin + vecAway * flDist;

//    m_Route[0].vecLocation.x = vecDest.x;
//    m_Route[0].vecLocation.y = vecDest.y;
//   m_Route[0].vecLocation.z = pev->origin.z;
//    m_Route[0].iType = bits_MF_TO_LOCATION;
//    m_movementGoal = RouteClassify( m_Route[0].iType );
	BuildRoute( vecDest, bits_MF_TO_LOCATION, nullptr );
}

//=========================================================
// Touch - the rat can still be crushed by a moving player.
//=========================================================
void CRat::Touch( CBaseEntity *pOther )
{
	Vector vecSpot;
	TraceResult tr;

	if( m_fDying || !pOther || pOther->pev->velocity == g_vecZero || !pOther->IsPlayer() )
		return;

	vecSpot = pev->origin + Vector( 0, 0, 8 );
	UTIL_TraceLine( vecSpot, vecSpot + Vector( 0, 0, -24 ), ignore_monsters, ENT( pev ), &tr );

	// Use the normal red-blood decal rather than the roach's yellow-blood decal.
	UTIL_DecalTrace( &tr, DECAL_BLOOD1 + RANDOM_LONG( 0, 5 ) );

	TakeDamage( pOther->pev, pOther->pev, pev->health, DMG_CRUSH );
}

//=========================================================
// SetYawSpeed - allows each sequence to have a different
// turn rate associated with it.
//=========================================================
void CRat::SetYawSpeed()
{
	pev->yaw_speed = 120;
}

//=========================================================
// Spawn
//=========================================================
void CRat::Spawn()
{
	Precache();

	SET_MODEL( ENT( pev ), "models/bigrat.mdl" );
	UTIL_SetSize( pev, Vector( -1, -1, 0 ), Vector( 1, 1, 2 ) );

	m_fCanBleed = TRUE;

	pev->solid = SOLID_SLIDEBOX;
	pev->movetype = MOVETYPE_STEP;
	m_bloodColor = BLOOD_COLOR_RED;
	pev->effects = 0;
	pev->health = 1;
	m_flFieldOfView = 0.5;
	m_MonsterState = MONSTERSTATE_NONE;

	MonsterInit();
	SetActivity( ACT_IDLE );

	pev->view_ofs = Vector( 0, 0, 1 );
	pev->takedamage = DAMAGE_YES;
	m_fLightHacked = FALSE;
	m_fDying = FALSE;
	m_fDeathAnimationFinished = FALSE;
	m_flLastLightLevel = -1;
	m_iMode = RAT_IDLE;
	m_flNextSmellTime = gpGlobals->time;
}

//=========================================================
// Precache - precaches all resources this monster needs.
//=========================================================
void CRat::Precache()
{
	PRECACHE_MODEL( "models/bigrat.mdl" );

	PRECACHE_SOUND( "rat/smallrat_die.wav" );
}

//=========================================================
// Killed - leave the dead rat in the world and play its death animation once.
//=========================================================
void CRat::Killed( entvars_t *pevAttacker, int iGib )
{
	if( m_fDying )
		return;

	pev->deadflag = DEAD_DYING;
	m_fDying = TRUE;
	m_fDeathAnimationFinished = TRUE; // Stay frozen unless a death sequence is configured below.
	pev->solid = SOLID_NOT;
//	pev->movetype = MOVETYPE_NONE;
	pev->takedamage = DAMAGE_NO;
	pev->velocity = g_vecZero;
	pev->avelocity = g_vecZero;
	pev->framerate = 1.0f;
	m_flGroundSpeed = 0;

	ClearShockEffect();

	// Play the die1 sequence exactly once, even if the model marks it as looping.
	int iDeathSequence = LookupSequence( "die1" );
	if( iDeathSequence >= 0 )
	{
		pev->sequence = iDeathSequence;
		pev->frame = 0.0f;
		ResetSequenceInfo();
		m_fSequenceLoops = FALSE;
		m_fDeathAnimationFinished = FALSE;
	}

	EMIT_SOUND_DYN( ENT( pev ), CHAN_VOICE, "rat/smallrat_die.wav", 0.8, ATTN_NORM, 0, 100 );

	CSoundEnt::InsertSound( bits_SOUND_WORLD, pev->origin, 128, 1 );

	CBaseEntity *pOwner = CBaseEntity::Instance( pev->owner );
	if( pOwner )
		pOwner->DeathNotice( pev );

	if( !m_fDeathAnimationFinished )
	   SetNextThink( 0.1 );
	else
	{
		SetThink( nullptr );
		pev->nextthink = 0;
	}
}

//=========================================================
// MonsterThink, overridden for rats.
//=========================================================
void CRat::MonsterThink()
{
	// A dead rat only advances its non-looping death sequence. Once it reaches
	// the end, freeze on that final frame and stop thinking permanently.
	if( m_fDying )
	{
		StudioFrameAdvance();

		if( m_fSequenceFinished )
		{
			pev->deadflag = DEAD_DEAD;
			StopAnimation();	// framerate = 0
			SetThink( nullptr );
			pev->nextthink = 0;
		}
		else
			SetNextThink( 0.05 );

		return;
	}

	CBaseEntity *pPlayer = FindPlayerInRange( RAT_PLAYER_FEAR_DISTANCE );

	if( pPlayer || !FNullEnt( FIND_CLIENT_IN_PVS( edict() ) ) || HaveCamerasInPVS( edict() ) )
		SetNextThink( 0.1 );
	else
		SetNextThink( RANDOM_FLOAT( 1, 1.5 ) );

	float flInterval = StudioFrameAdvance();
	UpdateShockEffect();

	if( !m_fLightHacked )
	{
		// Let the world finish spawning before sampling the initial light level.
		SetNextThink( 1 );
		m_fLightHacked = TRUE;
		return;
	}
	else if( m_flLastLightLevel < 0 )
	{
		m_flLastLightLevel = GETENTITYILLUM( ENT( pev ) );
	}

	// Player fear takes priority over feeding, boredom, and light reactions.
	if( pPlayer && m_iMode != RAT_SCARED_BY_PLAYER )
	{
		PickFleeDest( pPlayer );
		SetActivity( ACT_RUN );
	}
	else
	{
		switch( m_iMode )
		{
		case RAT_IDLE:
		case RAT_EAT:
		{
			// Occasionally look around for frightening entities.
			if( RANDOM_LONG( 0, 3 ) == 1 )
			{
				Look( 150 );
				if( HasConditions( bits_COND_SEE_FEAR ) )
				{
					Eat( 30 + RANDOM_LONG( 0, 14 ) );
					PickNewDest( RAT_SCARED_BY_ENT );
					SetActivity( ACT_RUN );
				}
				else if( RANDOM_LONG( 0, 149 ) == 1 )
				{
					PickNewDest( RAT_BORED );
					SetActivity( ACT_WALK );

					if( m_iMode == RAT_EAT )
						Eat( 30 + RANDOM_LONG( 0, 14 ) );
				}
			}

			// Don't do this stuff if eating.
			if( m_iMode == RAT_IDLE )
			{
				if( FShouldEat() )
					Listen();

				if( GETENTITYILLUM( ENT( pev ) ) > m_flLastLightLevel )
				{
					PickNewDest( RAT_SCARED_BY_LIGHT );
					SetActivity( ACT_RUN );
				}
				else if( HasConditions( bits_COND_SMELL_FOOD ) )
				{
					CSound *pSound = CSoundEnt::SoundPointerForIndex( m_iAudibleList );

					// Only move toward food on approximately the same Z-plane.
					if( pSound && fabs( pSound->m_vecOrigin.z - pev->origin.z ) <= 3 )
					{
						PickNewDest( RAT_SMELL_FOOD );
						SetActivity( ACT_WALK );
					}
				}
			}

			break;
		}

		case RAT_SCARED_BY_LIGHT:
		{
			// Stop once the rat reaches a spot at least as dark as where it started.
			if( GETENTITYILLUM( ENT( pev ) ) <= m_flLastLightLevel )
			{
				SetActivity( ACT_IDLE );
				m_flLastLightLevel = GETENTITYILLUM( ENT( pev ) );
			}
			break;
		}

		case RAT_SCARED_BY_PLAYER:
			// Keep following the current flee destination. A new one is selected
			// when this destination is reached and the player is still in range.
			break;
		}
	}

	if( m_flGroundSpeed != 0 )
		Move( flInterval );
}

//=========================================================
// Picks a new spot for the rat to run to.
//=========================================================
void CRat::PickNewDest( int iCondition )
{
	Vector vecNewDir;
	Vector vecDest;
	float flDist;

	m_iMode = iCondition;

	if( m_iMode == RAT_SMELL_FOOD )
	{
		// Find the food and go there.
		CSound *pSound = CSoundEnt::SoundPointerForIndex( m_iAudibleList );

		if( pSound )
		{
			m_Route[0].vecLocation.x = pSound->m_vecOrigin.x + (3 - RANDOM_LONG( 0, 5 ));
			m_Route[0].vecLocation.y = pSound->m_vecOrigin.y + (3 - RANDOM_LONG( 0, 5 ));
			m_Route[0].vecLocation.z = pSound->m_vecOrigin.z;
			m_Route[0].iType = bits_MF_TO_LOCATION;
			m_movementGoal = RouteClassify( m_Route[0].iType );
			return;
		}
	}

	do
	{
		// Choose a random destination at least 128 units away.
		vecNewDir.x = RANDOM_FLOAT( -1, 1 );
		vecNewDir.y = RANDOM_FLOAT( -1, 1 );
		flDist = 256 + RANDOM_LONG( 0, 255 );
		vecDest = pev->origin + vecNewDir * flDist;
	} while( (vecDest - pev->origin).Length2D() < 128 );

	m_Route[0].vecLocation.x = vecDest.x;
	m_Route[0].vecLocation.y = vecDest.y;
	m_Route[0].vecLocation.z = pev->origin.z;
	m_Route[0].iType = bits_MF_TO_LOCATION;
	m_movementGoal = RouteClassify( m_Route[0].iType );
}

//=========================================================
// Rat's move function.
//=========================================================
void CRat::Move( float flInterval )
{
	float flWaypointDist;

	// hack
	float flSpeed = m_flGroundSpeed * 1.5f;

	flWaypointDist = (m_Route[m_iRouteIndex].vecLocation - pev->origin).Length2D();
	MakeIdealYaw( m_Route[m_iRouteIndex].vecLocation );

	ChangeYaw( pev->yaw_speed );
	UTIL_MakeVectors( pev->angles );

	if( RANDOM_LONG( 0, 7 ) == 1 )
	{
		// Occasionally check for a blocked path.
		if( !WALK_MOVE( ENT( pev ), pev->ideal_yaw, 4, WALKMOVE_NORMAL ) )
		{
			if( m_iMode == RAT_SCARED_BY_PLAYER )
			{
				CBaseEntity *pThreat = FindPlayerInRange( RAT_PLAYER_FEAR_DISTANCE );
				if( pThreat )
					PickFleeDest( pThreat );
				else
					PickNewDest( RAT_IDLE );
			}
			else
			{
				PickNewDest( m_iMode );
			}
		}
	}

	WALK_MOVE( ENT( pev ), pev->ideal_yaw, flSpeed * flInterval, WALKMOVE_NORMAL );

	if( flWaypointDist <= flSpeed * flInterval )
	{
		// There are more waypoints in this route.
		if( !(m_Route[m_iRouteIndex].iType & bits_MF_IS_GOAL) )
		{
			AdvanceRoute( flWaypointDist );
		}
		else
		{
			// We've reached the final destination.
			SetActivity( ACT_IDLE );
			m_flLastLightLevel = GETENTITYILLUM( ENT( pev ) );

			if( m_iMode == RAT_SMELL_FOOD )
				m_iMode = RAT_EAT;
			else
				m_iMode = RAT_IDLE;
		}
	}

	// Preserve the flee direction while a player is close; don't replace it
	// with an arbitrary random destination.
	if( RANDOM_LONG( 0, 149 ) == 1 &&
		m_iMode != RAT_SCARED_BY_LIGHT &&
		m_iMode != RAT_SMELL_FOOD &&
		m_iMode != RAT_SCARED_BY_PLAYER )
	{
		PickNewDest( RAT_IDLE );
	}
}

//=========================================================
// Look - the rat can virtually see 360 degrees, like the roach.
//=========================================================
void CRat::Look( int iDistance )
{
	CBaseEntity *pSightEnt = nullptr;
	CBaseEntity *pPreviousEnt;
	int iSighted = 0;

	// Don't let visibility information from last frame sit around!
	ClearConditions( bits_COND_SEE_HATE | bits_COND_SEE_DISLIKE | bits_COND_SEE_ENEMY | bits_COND_SEE_FEAR );

	// Don't let monsters outside the player's PVS act up.
	if( FNullEnt( FIND_CLIENT_IN_PVS( edict() ) ) && !HaveCamerasInPVS( edict() ) )
		return;

	m_pLink = nullptr;
	pPreviousEnt = this;

	// Examine all entities within a reasonable radius.
	while( (pSightEnt = UTIL_FindEntityInSphere( pSightEnt, pev->origin, iDistance )) != nullptr )
	{
		if( pSightEnt->IsPlayer() || FBitSet( pSightEnt->pev->flags, FL_MONSTER ) )
		{
			if( !FBitSet( pSightEnt->pev->flags, FL_NOTARGET ) && pSightEnt->pev->health > 0 )
			{
				pPreviousEnt->m_pLink = pSightEnt;
				pSightEnt->m_pLink = nullptr;
				pPreviousEnt = pSightEnt;

				// Player fear is handled directly by FindPlayerInRange().
				// This relationship check preserves the roach's behavior for other entities.
				if( !pSightEnt->IsPlayer() )
				{
					switch( IRelationship( pSightEnt ) )
					{
					case R_FR:
						iSighted |= bits_COND_SEE_FEAR;
						break;
					case R_NO:
						break;
					default:
						ALERT( at_debug, "%s can't assess %s\n", STRING( pev->classname ), STRING( pSightEnt->pev->classname ) );
						break;
					}
				}
			}
		}
	}

	SetConditions( iSighted );
}
/***
*
*	Copyright (c) 1996-2001, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
/*

===== generic grenade.cpp ========================================================

*/

#include <cmath>
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "monsters.h"
#include "weapons.h"
#include "nodes.h"
#include "soundent.h"
#include "decals.h"
#include "pm_movevars.h"
#include "pm_shared.h"
#include "pm_defs.h"
#include <FranUtils.hpp>
#include "explode.h"

#define NadeVectorSubtract(a,b,c) {(c)[0]=(a)[0]-(b)[0];(c)[1]=(a)[1]-(b)[1];(c)[2]=(a)[2]-(b)[2];}

float Distance(const float* v1, const float* v2);

enum nadedir
{
	NADEDIR_WTF = -1,
	NADEDIR_NOPE = 0,
	NADEDIR_FRONT = 1,
	NADEDIR_RIGHT,
	NADEDIR_REAR,
	NADEDIR_LEFT,
};

LINK_ENTITY_TO_CLASS( grenade, CGrenade );

// Grenades flagged with this will be triggered when the owner calls detonateSatchelCharges
#define SF_DETONATE		0x0001

void CGrenade::ShootShrapnel()
{
	/*
	int i;
	TraceResult tr;

	Vector forward = { gpGlobals->v_forward.x, gpGlobals->v_forward.y * m_iLineCountNextRot, gpGlobals->v_forward.z};

	UTIL_TraceLine(pev->origin, pev->origin + Vector(0, 0, -32), ignore_monsters, ENT(pev), &tr);

	// do damage, paint decals
	if (tr.flFraction != 1.0)
	{

	}
	*/
}

//
// Grenade Explode
//
void CGrenade::Explode( Vector vecSrc, Vector vecAim )
{
	TraceResult tr;
	UTIL_TraceLine ( pev->origin, pev->origin + Vector ( 0, 0, -32 ),  ignore_monsters, ENT(pev), & tr);

	Explode( &tr, DMG_BLAST );
}

// UNDONE: temporary scorching for PreAlpha - find a less sleazy permenant solution.
void CGrenade::Explode( TraceResult *pTrace, int bitsDamageType )
{
	float		flRndSound;// sound randomizer

	CBasePlayer* thePlayerPtr = nullptr;

	pev->model = iStringNull;//invisible
	pev->solid = SOLID_NOT;// intangible

	pev->takedamage = DAMAGE_NO;

	// Pull out of the wall a bit
	if ( pTrace->flFraction != 1.0 )
	{
		pev->origin = pTrace->vecEndPos + (pTrace->vecPlaneNormal * (pev->dmg - 24) * 0.6);
	}

	int iContents = UTIL_PointContents ( pev->origin );
	
	MESSAGE_BEGIN( MSG_PAS, SVC_TEMPENTITY, pev->origin );
		WRITE_BYTE( TE_EXPLOSION );		// This makes a dynamic light and the explosion sprites/sound
		WRITE_COORD( pev->origin.x );	// Send to PAS because of the sound
		WRITE_COORD( pev->origin.y );
		WRITE_COORD( pev->origin.z );
		if (iContents != CONTENTS_WATER)
		{
			//WRITE_SHORT( g_sModelIndexFireball );
			WRITE_SHORT(0);
		}
		else
		{
			WRITE_SHORT( 0 );
		}
		WRITE_BYTE( (pev->dmg - 50) * .60  ); // scale * 10
		WRITE_BYTE( 15  ); // framerate
		WRITE_BYTE( TE_EXPLFLAG_NONE );
	MESSAGE_END();

//RENDERERS START
	FranUtils::EmitDlight(pev->origin, 16, { 255, 255, 160 }, 2, 50);
	UTIL_ScreenShake(pev->origin, 100, 30, 1, 400);

	if(iContents != CONTENTS_WATER)
		UTIL_Particle("explosion_cluster.txt", pev->origin, g_vecZero, 1);
	else
	{
		TraceResult tr;
		Vector vecSrc = pev->origin;
		Vector vecEnd = vecSrc + Vector(0, 0, 1);
		int traceContent;

		UTIL_TraceLine(vecSrc, vecEnd, ignore_monsters, ENT(pev), &tr);
		traceContent = UTIL_PointContents(tr.vecEndPos);

		while (traceContent == CONTENTS_WATER)
		{
			vecEnd = vecEnd + Vector(0, 0, 1);
			UTIL_TraceLine(vecSrc, vecEnd, ignore_monsters, ENT(pev), &tr);
			traceContent = UTIL_PointContents(tr.vecEndPos);
		}

		if (traceContent != CONTENTS_WATER)
		{
			// particle
			UTIL_Particle("water_shoot_cluster.txt", tr.vecEndPos + Vector(0, 0, 5), Vector(0, 0, 2), 1);

			// play sound
			switch (RANDOM_LONG(1, 3))
			{
			case 1:
				UTIL_EmitAmbientSound(ENT(0), tr.vecEndPos + Vector(0, 0, 5), "items/water_splash/water_splash1.wav", 1, ATTN_NORM, 0, 100);
				break;
			case 2:
				UTIL_EmitAmbientSound(ENT(0), tr.vecEndPos + Vector(0, 0, 5), "items/water_splash/water_splash2.wav", 1, ATTN_NORM, 0, 100);
				break;
			case 3:
				UTIL_EmitAmbientSound(ENT(0), tr.vecEndPos + Vector(0, 0, 5), "items/water_splash/water_splash3.wav", 1, ATTN_NORM, 0, 100);
				break;
			}
		}
	}
//RENDERERS END

	CSoundEnt::InsertSound ( bits_SOUND_COMBAT, pev->origin, NORMAL_EXPLOSION_VOLUME, 3.0 );
	entvars_t *pevOwner;
	if ( pev->owner )
		pevOwner = VARS( pev->owner );
	else
		pevOwner = nullptr;

	pev->owner = nullptr; // can't traceline attack owner if this is set

	if (!thePlayerPtr) 
	{
		for (int i = 1; i <= gpGlobals->maxClients; i++)
		{
			CBasePlayer* pPlayer = dynamic_cast<CBasePlayer*>(UTIL_PlayerByIndex(i));
			if (!pPlayer) // Failed to retrieve a player at this index, skip and move on to the next one
				continue;

			thePlayerPtr = pPlayer;
		}
	}

	if (thePlayerPtr)
	{
		float plrHeathOld = plrHeathOld = thePlayerPtr->pev->health;
		RadiusDamage ( pev, pevOwner, pev->dmg, CLASS_NONE, bitsDamageType );
		float plrHeathDif = plrHeathDif = (plrHeathOld - thePlayerPtr->pev->health) * 8.0f;
		//UTIL_ScreenShake(pev->origin, plrHeathDif, 255.0f, plrHeathDif / 80.0f, plrHeathDif * 8.0f);
		//												  (plrHeathDif / 8) / 10
		if (Distance(thePlayerPtr->pev->origin, pev->origin) < 250.0f)
		{
			float volu = (150 - Distance(thePlayerPtr->pev->origin, pev->origin)) / 125; if (volu < 0) volu = 0;
			switch (CalcDamageDirection(pev->origin, thePlayerPtr))
			{
			case NADEDIR_FRONT:
				EMIT_SOUND_DYN(ENT(thePlayerPtr->pev), CHAN_AUTO, "player/earringing.wav", volu, ATTN_NORM, 0, 100);
				break;
			case NADEDIR_RIGHT:
				EMIT_SOUND_DYN(ENT(thePlayerPtr->pev), CHAN_AUTO, "player/earringing_right.wav", volu, ATTN_NORM, 0, 100);
				break;
			case NADEDIR_REAR:
				EMIT_SOUND_DYN(ENT(thePlayerPtr->pev), CHAN_AUTO, "player/earringing.wav", volu, ATTN_NORM, 0, 100);
				break;
			case NADEDIR_LEFT:
				EMIT_SOUND_DYN(ENT(thePlayerPtr->pev), CHAN_AUTO, "player/earringing_left.wav", volu, ATTN_NORM, 0, 100);
				break;
			case NADEDIR_WTF:
			case NADEDIR_NOPE:
			default:
				break;
			}
		}
	}
	else
	{
		RadiusDamage(pev, pevOwner, pev->dmg, CLASS_NONE, bitsDamageType);
	}

	if (m_bSimulateShrapnel)
		ShootShrapnel();

	/*
	if ( RANDOM_FLOAT( 0 , 1 ) < 0.5 )
	{
		UTIL_DecalTrace( pTrace, DECAL_SCORCH1 );
	}
	else
	{
		UTIL_DecalTrace( pTrace, DECAL_SCORCH2 );
	}
	*/

//RENDERERS START
	UTIL_CustomDecal(pTrace, "expscorch");
//RENDERERS END

	flRndSound = RANDOM_FLOAT( 0 , 1 );

	switch ( RANDOM_LONG( 0, 2 ) )
	{
		case 0:	EMIT_SOUND(ENT(pev), CHAN_VOICE, "weapons/debris1.wav", 0.55, ATTN_NORM);	break;
		case 1:	EMIT_SOUND(ENT(pev), CHAN_VOICE, "weapons/debris2.wav", 0.55, ATTN_NORM);	break;
		case 2:	EMIT_SOUND(ENT(pev), CHAN_VOICE, "weapons/debris3.wav", 0.55, ATTN_NORM);	break;
	}

	pev->effects |= EF_NODRAW;
	SetThink( &CGrenade::Smoke );
	pev->velocity = g_vecZero;
	SetNextThink( 0.3 );

	if (iContents != CONTENTS_WATER)
	{
		int sparkCount = RANDOM_LONG(0,3);
		for ( int i = 0; i < sparkCount; i++ )
			Create( "spark_shower", pev->origin, pTrace->vecPlaneNormal, nullptr );
	}
}

int CGrenade::CalcDamageDirection(Vector vecFrom, CBasePlayer* playaPtr)
{
	Vector	forward, right, up;
	float	side, front;
	Vector vecOrigin, vecAngles;

	if (!vecFrom[0] && !vecFrom[1] && !vecFrom[2])
	{
		m_fAttackFront = m_fAttackRear = m_fAttackRight = m_fAttackLeft = 0;
		return -1;
	}


	memcpy(vecOrigin, playaPtr->pev->origin, sizeof(Vector));
	memcpy(vecAngles, playaPtr->pev->angles, sizeof(Vector));


	NadeVectorSubtract(vecFrom, vecOrigin, vecFrom);

	float flDistToTarget = vecFrom.Length();

	vecFrom = vecFrom.Normalize();
	g_engfuncs.pfnAngleVectors(vecAngles, forward, right, up);

	front = DotProduct(vecFrom, right);
	side = DotProduct(vecFrom, forward);

	if (flDistToTarget <= 50)
	{
		m_fAttackFront = m_fAttackRear = m_fAttackRight = m_fAttackLeft = 1;
	}
	else
	{
		if (side > 0)
		{
			if (side > 0.3)
				m_fAttackFront = V_max(m_fAttackFront, side);
		}
		else
		{
			float f = fabs(side);
			if (f > 0.3)
				m_fAttackRear = V_max(m_fAttackRear, f);
		}

		if (front > 0)
		{
			if (front > 0.3)
				m_fAttackRight = V_max(m_fAttackRight, front);
		}
		else
		{
			float f = fabs(front);
			if (f > 0.3)
				m_fAttackLeft = V_max(m_fAttackLeft, f);
		}
	}
	return EmitDir();
}

int CGrenade::EmitDir()
{
	if (!(m_fAttackFront || m_fAttackRear || m_fAttackLeft || m_fAttackRight))
		return 0;

	if	(m_fAttackFront > 0.4)	return NADEDIR_FRONT;
	else m_fAttackFront = 0;

	if	(m_fAttackRight > 0.4)	return NADEDIR_RIGHT;
	else m_fAttackRight = 0;

	if	(m_fAttackRear > 0.4)	return NADEDIR_REAR;
	else m_fAttackRear = 0;

	if	(m_fAttackLeft > 0.4)	return NADEDIR_LEFT;
	else m_fAttackLeft = 0;

	return 0;
}

void CGrenade::Smoke()
{
	if (UTIL_PointContents ( pev->origin ) == CONTENTS_WATER)
	{
		UTIL_Bubbles( pev->origin - Vector( 64, 64, 64 ), pev->origin + Vector( 64, 64, 64 ), 100 );
	}
	else
	{
		MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, pev->origin );
			WRITE_BYTE( TE_SMOKE );
			WRITE_COORD( pev->origin.x );
			WRITE_COORD( pev->origin.y );
			WRITE_COORD( pev->origin.z );
			WRITE_SHORT( g_sModelIndexSmoke );
			WRITE_BYTE( (pev->dmg - 50) * 0.80 ); // scale * 10
			WRITE_BYTE( 12  ); // framerate
		MESSAGE_END();
	}
	UTIL_Remove( this );
}


void CGrenade::Killed( entvars_t *pevAttacker, int iGib )
{
	Detonate( );
}


// Timed grenade, this think is called when time runs out.
void CGrenade::DetonateUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	SetThink( &CGrenade::Detonate );
	SetNextThink( 0 );
}

void CGrenade::PreDetonate()
{
	CSoundEnt::InsertSound ( bits_SOUND_DANGER, pev->origin, 400, 0.3 );

	SetThink( &CGrenade::Detonate );
	SetNextThink( 1 );
}


void CGrenade::Detonate()
{
	TraceResult tr;
	Vector		vecSpot;// trace starts here!

	vecSpot = pev->origin + Vector ( 0 , 0 , 8 );
	UTIL_TraceLine ( vecSpot, vecSpot + Vector ( 0, 0, -40 ),  ignore_monsters, ENT(pev), & tr);

	Explode( &tr, DMG_BLAST );
}


//
// Contact grenade, explode when it touches something
// 
void CGrenade::ExplodeTouch( CBaseEntity *pOther )
{
	TraceResult tr;
	Vector		vecSpot;// trace starts here!

	pev->enemy = pOther->edict();

	vecSpot = pev->origin - pev->velocity.Normalize() * 32;
	UTIL_TraceLine( vecSpot, vecSpot + pev->velocity.Normalize() * 64, ignore_monsters, ENT(pev), &tr );

	Explode( &tr, DMG_BLAST );
}


void CGrenade::DangerSoundThink()
{
	if (!IsInWorld())
	{
		UTIL_Remove( this );
		return;
	}

	CSoundEnt::InsertSound ( bits_SOUND_DANGER, pev->origin + pev->velocity * 0.5, pev->velocity.Length( ), 0.2 );
	SetNextThink( 0.2 );

	// create trail
	if( !bTrailCreated && m_iTrail )
	{
		MESSAGE_BEGIN( MSG_BROADCAST, SVC_TEMPENTITY );
			WRITE_BYTE( TE_BEAMFOLLOW );
			WRITE_SHORT( entindex() );	// entity
			WRITE_SHORT( m_iTrail );	// model
			WRITE_BYTE( 4 ); // life
			WRITE_BYTE( 2 );  // width
			WRITE_BYTE( 160 );   // r
			WRITE_BYTE( 160 );   // g
			WRITE_BYTE( 160 );   // b
			WRITE_BYTE( 150 );	// brightness
		MESSAGE_END();

		bTrailCreated = true;
	}

	if (pev->waterlevel != 0 && pev->watertype > CONTENT_FLYFIELD)
	{
		pev->velocity = pev->velocity * 0.5;
	}
}


void CGrenade::BounceTouch( CBaseEntity *pOther )
{
	// don't hit the guy that launched this grenade
	if ( pOther->edict() == pev->owner )
		return;

	// only do damage if we're moving fairly fast
	if (m_flNextAttack < gpGlobals->time && pev->velocity.Length() > 100)
	{
		entvars_t *pevOwner = VARS( pev->owner );
		if (pevOwner)
		{
			TraceResult tr = UTIL_GetGlobalTrace( );
			ClearMultiDamage( );
			pOther->TraceAttack(pevOwner, 1, gpGlobals->v_forward, &tr, DMG_CLUB ); 
			ApplyMultiDamage( pev, pevOwner);
		}
		m_flNextAttack = gpGlobals->time + 1.0; // debounce
	}

	Vector vecTestVelocity;
	// pev->avelocity = Vector (300, 300, 300);

	// this is my heuristic for modulating the grenade velocity because grenades dropped purely vertical
	// or thrown very far tend to slow down too quickly for me to always catch just by testing velocity. 
	// trimming the Z velocity a bit seems to help quite a bit.
	vecTestVelocity = pev->velocity; 
	vecTestVelocity.z *= 0.45;

	if ( !m_fRegisteredSound && vecTestVelocity.Length() <= 60 )
	{
		//ALERT( at_console, "Grenade Registered!: %f\n", vecTestVelocity.Length() );

		// grenade is moving really slow. It's probably very close to where it will ultimately stop moving. 
		// go ahead and emit the danger sound.
		
		// register a radius louder than the explosion, so we make sure everyone gets out of the way
		CSoundEnt::InsertSound ( bits_SOUND_DANGER, pev->origin, pev->dmg / 0.4, 0.3 );
		m_fRegisteredSound = TRUE;
	}

	if (pev->flags & FL_ONGROUND)
	{
		// add a bit of static friction
		pev->velocity = pev->velocity * 0.8;

		pev->sequence = RANDOM_LONG( 1, 1 );
	}
	else
	{
		// play bounce sound
		BounceSound();
	}
	pev->framerate = pev->velocity.Length() / 200.0;
	if (pev->framerate > 1.0)
		pev->framerate = 1;
	else if (pev->framerate < 0.5)
		pev->framerate = 0;

}

void CGrenade::SlideTouch( CBaseEntity *pOther )
{
	// don't hit the guy that launched this grenade
	if ( pOther->edict() == pev->owner )
		return;

	// pev->avelocity = Vector (300, 300, 300);

	if (pev->flags & FL_ONGROUND)
	{
		// add a bit of static friction
		pev->velocity = pev->velocity * 0.95;

		if (pev->velocity.x != 0 || pev->velocity.y != 0)
		{
			// maintain sliding sound
		}
	}
	else
	{
		BounceSound();
	}
}

void CGrenade :: BounceSound()
{
	switch ( RANDOM_LONG( 0, 2 ) )
	{
	case 0:	EMIT_SOUND(ENT(pev), CHAN_VOICE, "weapons/grenade_hit1.wav", 0.25, ATTN_NORM);	break;
	case 1:	EMIT_SOUND(ENT(pev), CHAN_VOICE, "weapons/grenade_hit2.wav", 0.25, ATTN_NORM);	break;
	case 2:	EMIT_SOUND(ENT(pev), CHAN_VOICE, "weapons/grenade_hit3.wav", 0.25, ATTN_NORM);	break;
	}

//	FranUtils::EmitDlight(Vector(pev->origin.x, pev->origin.y, pev->origin.z + 10.0f), 8, {255, 0, 0}, 2.0f, 100);
}

void CGrenade :: TumbleThink()
{
	if (!IsInWorld())
	{
		UTIL_Remove( this );
		return;
	}

	StudioFrameAdvance( );
	SetNextThink( 0.1 );

	int pitch = 130 - ((pev->dmgtime - gpGlobals->time) * 10);
//	ALERT( at_console, "pitch %i\n", pitch );
	// Aynekko: PITCH DOESN'T CHANGE!!!!! Fix this somehow
	EMIT_SOUND_DYN( ENT(pev), CHAN_BODY, "weapons/fuse_burn.wav", 1.0, ATTN_NORM, SND_CHANGE_PITCH | SND_CHANGE_VOL, pitch );
	UTIL_Sparks( pev->origin );

	if (pev->dmgtime - 1 < gpGlobals->time)
	{
		CSoundEnt::InsertSound ( bits_SOUND_DANGER, pev->origin + pev->velocity * (pev->dmgtime - gpGlobals->time), 400, 0.1 );
	}

	if (pev->dmgtime <= gpGlobals->time)
	{
		SetThink( &CGrenade::Detonate );
		STOP_SOUND( edict(), CHAN_BODY, "weapons/fuse_burn.wav" );
	}
	if (pev->waterlevel != 0 && pev->watertype > CONTENT_FLYFIELD)
	{
		pev->velocity = pev->velocity * 0.5;
		pev->framerate = 0.2;
	}
}


void CGrenade:: Spawn()
{
	pev->movetype = MOVETYPE_BOUNCE;
	pev->classname = MAKE_STRING( "grenade" );
	
	pev->solid = SOLID_BBOX;

	SET_MODEL(ENT(pev), "models/grenade.mdl");
	UTIL_SetSize(pev, Vector( 0, 0, 0), Vector(0, 0, 0));

	pev->dmg = 100;
	m_fRegisteredSound = FALSE;
}


CGrenade *CGrenade::ShootContact( entvars_t *pevOwner, Vector vecStart, Vector vecVelocity )
{
	CGrenade *pGrenade = GetClassPtr( (CGrenade *)nullptr );
	pGrenade->Spawn();
	// contact grenades arc lower
	pGrenade->pev->gravity = 0.5;// lower gravity since grenade is aerodynamic and engine doesn't know it.
	UTIL_SetOrigin( pGrenade, vecStart );
	pGrenade->pev->velocity = vecVelocity;
	pGrenade->pev->angles = UTIL_VecToAngles (pGrenade->pev->velocity);
	pGrenade->pev->owner = ENT(pevOwner);
	
	// make monsters afaid of it while in the air
	pGrenade->SetThink( &CGrenade::DangerSoundThink );
	pGrenade->SetNextThink( 0.1 );
	
	// Tumble in air
	//pGrenade->pev->avelocity.x = RANDOM_FLOAT ( -100, -500 );
	
	// Explode on contact
	pGrenade->SetTouch( &CGrenade::ExplodeTouch );

	pGrenade->pev->dmg = gSkillData.plrDmgM203Grenade;

	pGrenade->bTrailCreated = false;

	return pGrenade;
}


CGrenade * CGrenade:: ShootTimed( entvars_t *pevOwner, Vector vecStart, Vector vecVelocity, float time )
{
	CGrenade *pGrenade = GetClassPtr( (CGrenade *)nullptr );
	pGrenade->Spawn();
	UTIL_SetOrigin( pGrenade, vecStart );
	pGrenade->pev->velocity = vecVelocity;
	pGrenade->pev->angles = UTIL_VecToAngles(pGrenade->pev->velocity);
	pGrenade->pev->owner = ENT(pevOwner);
	
	pGrenade->SetTouch( &CGrenade::BounceTouch );	// Bounce if touched
	
	// Take one second off of the desired detonation time and set the think to PreDetonate. PreDetonate
	// will insert a DANGER sound into the world sound list and delay detonation for one second so that 
	// the grenade explodes after the exact amount of time specified in the call to ShootTimed(). 

	pGrenade->pev->dmgtime = gpGlobals->time + time;
	pGrenade->SetThink( &CGrenade::TumbleThink );
	pGrenade->SetNextThink( 0.1 );
	if (time < 0.1)
	{
		pGrenade->SetNextThink( 0 );
		pGrenade->pev->velocity = Vector( 0, 0, 0 );
	}
		
	pGrenade->pev->sequence = RANDOM_LONG( 3, 6 );
	pGrenade->pev->framerate = 1.0;

	// Tumble through the air
	// pGrenade->pev->avelocity.x = -400;

	pGrenade->pev->gravity = 0.5;
	pGrenade->pev->friction = 0.8;

	SET_MODEL(ENT(pGrenade->pev), "models/w_dynamite.mdl");
	pGrenade->pev->dmg = 125;
	// Aynekko - radius is set as dmg x 2.5, so 100 means 250 radius
	// I will set the damage to 125 so it will be 125 x 2.5 = 312.5

	return pGrenade;
}

//======================================================================
// Aynekko: The Rock
//======================================================================
CGrenade *CGrenade::ThrowRock( entvars_t *pevOwner, Vector vecStart, Vector vecVelocity, float time )
{
	CGrenade *pGrenade = GetClassPtr( (CGrenade *)nullptr );
	pGrenade->Spawn();
	UTIL_SetOrigin( pGrenade, vecStart );
	pGrenade->pev->velocity = vecVelocity;
	pGrenade->pev->angles = UTIL_VecToAngles( pGrenade->pev->velocity );
	pGrenade->pev->owner = ENT( pevOwner );
	pGrenade->SetTouch( &CGrenade::RockTouch );	// Bounce if touched

	// Take one second off of the desired detonation time and set the think to PreDetonate. PreDetonate
	// will insert a DANGER sound into the world sound list and delay detonation for one second so that 
	// the grenade explodes after the exact amount of time specified in the call to ShootTimed(). 

	pGrenade->pev->dmgtime = gpGlobals->time + time;
	pGrenade->SetThink( &CGrenade::RockTumbleThink );
	pGrenade->SetNextThink( 0.1 );
	if( time < 0.1 )
	{
		pGrenade->SetNextThink( 0 );
		pGrenade->pev->velocity = Vector( 0, 0, 0 );
	}

	pGrenade->pev->sequence = RANDOM_LONG( 3, 6 );
	pGrenade->pev->framerate = 1.0;
//	pGrenade->pev->scale = 10.0; // just for testing

	pGrenade->pev->gravity = 1.0;
	pGrenade->pev->friction = 1.0;

	SET_MODEL( ENT( pGrenade->pev ), "models/thug_rock.mdl" );
	pGrenade->pev->dmg = gSkillData.thugRockDmg;

	return pGrenade;
}

//========================================================================
// Aynekko: rotate in air
//========================================================================
void CGrenade::RockTumbleThink( void )
{
	const float speed = pev->velocity.Length();

	pev->avelocity.x = speed;

	if( pev->flags & FL_ONGROUND && speed < 0.5f )
	{
		// full stop
		pev->velocity = g_vecZero;
		pev->avelocity = g_vecZero;
		SetThink( &CBaseEntity::SUB_FadeOut );
		pev->nextthink = gpGlobals->time + 30;
	}
}

//========================================================================
// Aynekko: what happens when a rock touches a living being
//========================================================================
void CGrenade::RockTouch( CBaseEntity *pOther )
{
	// don't hit the guy that launched this rock
	if( pOther->edict() == pev->owner )
		return;

	// thump sound (hit something)
	if( m_flNextAttack < gpGlobals->time )
		EMIT_SOUND_DYN( ENT( pev ), CHAN_VOICE, "weapons/melee_hit.wav", 0.75, ATTN_NORM, 0, RANDOM_LONG( 95, 105 ) );

	if( pev->flags & FL_ONGROUND )
	{
		// add a bit of static friction
		pev->velocity = pev->velocity * 0.8;
	}

	// only interested in hurting living beings
	if( !pOther->IsPlayer() && !(pOther->pev->flags & FL_MONSTER) )
		return;

	// only do damage if we're moving fairly fast
	if( m_flNextAttack < gpGlobals->time && pev->velocity.Length() > 100 )
	{
		entvars_t *pevOwner = VARS( pev->owner );
		if( pevOwner )
		{
			TraceResult tr = UTIL_GetGlobalTrace();
			ClearMultiDamage();
			pOther->TraceAttack( pevOwner, pev->dmg, gpGlobals->v_forward, &tr, DMG_CLUB );
			ApplyMultiDamage( pev, pevOwner );
		}
		m_flNextAttack = gpGlobals->time + 1.0; // debounce
	}
}





//======================================================================
// Aynekko: molotov stuff for The Last Goodbye
//======================================================================

CGrenade *CGrenade::ShootMolotov( entvars_t *pevOwner, Vector vecStart, Vector vecVelocity, float time )
{
	CGrenade *pGrenade = GetClassPtr( (CGrenade *)NULL );
	pGrenade->Spawn();
	// contact grenades arc lower
	pGrenade->pev->gravity = 0.5;// lower gravity since grenade is aerodynamic and engine doesn't know it.
	pGrenade->pev->friction = 0.8;
	UTIL_SetOrigin( pGrenade, vecStart );
	pGrenade->pev->velocity = vecVelocity;
	pGrenade->pev->angles = UTIL_VecToAngles( pGrenade->pev->velocity );
	if( pevOwner )
		pGrenade->pev->owner = ENT( pevOwner );

	pGrenade->SetTouch( &CGrenade::MolotovTouch );	// Bounce if touched

	// perform "on ground" checks
	pGrenade->SetThink( &CGrenade::MolotovThink );
	pGrenade->SetNextThink( 0 );

	SET_MODEL( pGrenade->edict(), "models/w_molotov.mdl" );

	pGrenade->pev->sequence = RANDOM_LONG( 3, 5 );
	pGrenade->pev->body = 1;

	return pGrenade;
}

void CGrenade::MolotovTouch( CBaseEntity *pOther )
{
	// don't hit the guy that launched this grenade
	if( pOther->edict() == pev->owner )
		return;

	// only do damage if we're moving fairly fast
	if( m_flNextAttack < gpGlobals->time && pev->velocity.Length() > 100 )
	{
		entvars_t *pevOwner = VARS( pev->owner );
		if( pevOwner )
		{
			TraceResult tr = UTIL_GetGlobalTrace();
			ClearMultiDamage();
			pOther->TraceAttack( pevOwner, 1, gpGlobals->v_forward, &tr, DMG_CLUB );
			ApplyMultiDamage( pev, pevOwner );

			// explode!!!
			pev->framerate = 1.0f;
			SetThink( &CGrenade::MolotovExplode );
			SetTouch( NULL );
			SetNextThink( 0 );
		}
		m_flNextAttack = gpGlobals->time + 1.0; // debounce
	}

	Vector vecTestVelocity;
	// pev->avelocity = Vector (300, 300, 300);

	// this is my heuristic for modulating the grenade velocity because grenades dropped purely vertical
	// or thrown very far tend to slow down too quickly for me to always catch just by testing velocity. 
	// trimming the Z velocity a bit seems to help quite a bit.
	vecTestVelocity = pev->velocity;
	vecTestVelocity.z *= 0.45;

	if( !m_fRegisteredSound && vecTestVelocity.Length() <= 60 )
	{
		//ALERT( at_console, "Grenade Registered!: %f\n", vecTestVelocity.Length() );

		// grenade is moving really slow. It's probably very close to where it will ultimately stop moving. 
		// go ahead and emit the danger sound.

		// register a radius louder than the explosion, so we make sure everyone gets out of the way
		CSoundEnt::InsertSound( bits_SOUND_DANGER, pev->origin, pev->dmg / 0.4, 0.3 );
		m_fRegisteredSound = TRUE;
	}

	if( pev->flags & FL_ONGROUND )
	{
		// add a bit of static friction
		pev->velocity = pev->velocity * 0.8;

		pev->sequence = RANDOM_LONG( 1, 1 );
	}
	else
	{
		// play bounce sound
		BounceSound();
	}
	pev->framerate = pev->velocity.Length() / 200.0;
	if( pev->framerate > 1.0 )
		pev->framerate = 1;
	else if( pev->framerate < 0.5 )
		pev->framerate = 0;

}

void CGrenade::MolotovThink( void )
{
	// disable molotov upon contact with water surface
	if( pev->waterlevel != 0 )
	{
		DontThink();
		SetTouch( NULL );
		return;
	}
	
	if( pev->flags & FL_ONGROUND )
	{
		pev->framerate = 1.0f;
		SetThink( &CGrenade::MolotovExplode );
		SetNextThink( 0 );
		return;
	}

	pev->framerate = pev->velocity.Length() / 150.0;

	if( pev->framerate > 1.5f )
		pev->framerate = 1.5f;
	else if( pev->framerate < 0.75f )
		pev->framerate = 0.75f;

	SetNextThink( 0 );
}

void CGrenade::MolotovExplode( void )
{
	SetTouch( NULL );
	DontThink();
	
	EMIT_SOUND( ENT( pev ), CHAN_VOICE, "weapons/molotov_break.wav", 1.0, ATTN_NORM );

	// light the fire!
	FranUtils::EmitDlight( Vector( pev->origin.x, pev->origin.y, pev->origin.z + 12 ), 14, { 255, 180, 0 }, MOLOTOV_BURNING_TIME + MOLOTOV_PARTICLE_OFFSET, 0 );

	Vector vecSpot = pev->origin;
	vecSpot.z += 10;
	//  Aynekko - this does NOT render. Why?
	MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, vecSpot );
	WRITE_BYTE(TE_SPRITE);
	WRITE_COORD( vecSpot.x );
	WRITE_COORD( vecSpot.y );
	WRITE_COORD( vecSpot.z + 10 );
	WRITE_SHORT( g_sModelIndexMolotovExplode );
	WRITE_BYTE( 25 ); // scale * 10
	WRITE_BYTE( 255 );
	MESSAGE_END();

	// create 24 fires...
	bool FireSoundCreated = false;
	int sound_count = 0;
	TraceResult tr;

	EMIT_SOUND( ENT( pev ), CHAN_BODY, "weapons/molotov_flame.wav", 1.0, ATTN_NORM );

	for( int i = 0; i < 10; i++ )
	{
		// trace a point in random direction, with 128 radius
		const int radius = 128;
	//	Vector forward = { gpGlobals->v_forward.x, gpGlobals->v_forward.y * m_iLineCountNextRot, gpGlobals->v_forward.z };
		Vector FireOrigin = pev->origin + Vector( RANDOM_LONG( -radius, radius ), RANDOM_LONG( -radius, radius ), 0 );

		UTIL_TraceLine( pev->origin, FireOrigin, ignore_monsters, ENT( pev ), &tr );

		// don't create fire inside a solid
		if( tr.fAllSolid || tr.flFraction < 1.0 )
			continue;

		CBaseEntity *pFire = CBaseEntity::Create( "fire", FireOrigin, pev->angles, edict() );

		/* // March 2026 - only one sound will be spawned now.
		if( pFire && sound_count < 3 )
		{
			// there must be at least one guaranteed sound to be audible
			if( !FireSoundCreated )
			{
				pFire->pev->fuser1 = gpGlobals->time;
				FireSoundCreated = true;
				sound_count++;
			}
			else // we have at least one sound already, so make subsequent sounds with 10% chance
			{
				if( RANDOM_LONG( 0, 100 ) < 10 )
				{
					pFire->pev->fuser1 = gpGlobals->time + RANDOM_FLOAT( 0.0, 1.0 );
					sound_count++;
				}
			}
		}*/
	}

	// the bottle magically disappears (breaks)
	UTIL_Remove( this );
}


CGrenade * CGrenade :: ShootSatchelCharge( entvars_t *pevOwner, Vector vecStart, Vector vecVelocity )
{
	CGrenade *pGrenade = GetClassPtr( (CGrenade *)nullptr );
	pGrenade->pev->movetype = MOVETYPE_BOUNCE;
	pGrenade->pev->classname = MAKE_STRING( "grenade" );
	
	pGrenade->pev->solid = SOLID_BBOX;

	SET_MODEL(ENT(pGrenade->pev), "models/grenade.mdl");	// Change this to satchel charge model

	UTIL_SetSize(pGrenade->pev, Vector( 0, 0, 0), Vector(0, 0, 0));

	pGrenade->pev->dmg = 200;
	UTIL_SetOrigin( pGrenade, vecStart );
	pGrenade->pev->velocity = vecVelocity;
	pGrenade->pev->angles = g_vecZero;
	pGrenade->pev->owner = ENT(pevOwner);
	
	// Detonate in "time" seconds
	pGrenade->SetThink( &CGrenade::SUB_DoNothing );
	pGrenade->SetUse( &CGrenade::DetonateUse );
	pGrenade->SetTouch( &CGrenade::SlideTouch );
	pGrenade->pev->spawnflags = SF_DETONATE;

	pGrenade->pev->friction = 0.9;

	return pGrenade;
}



void CGrenade :: UseSatchelCharges( entvars_t *pevOwner, SATCHELCODE code )
{
	edict_t *pentOwner;

	if ( !pevOwner )
		return;

	CBaseEntity	*pOwner = CBaseEntity::Instance( pevOwner );

	pentOwner = pOwner->edict();

	CBaseEntity *pEnt = UTIL_FindEntityByClassname( nullptr, "grenade" );
	while ( pEnt )
	{
		if ( FBitSet( pEnt->pev->spawnflags, SF_DETONATE ) && pEnt->pev->owner == pentOwner )
		{
			if ( code == SATCHEL_DETONATE )
				pEnt->Use( pOwner, pOwner, USE_ON, 0 );
			else	// SATCHEL_RELEASE
				pEnt->pev->owner = nullptr;
		}
		pEnt = UTIL_FindEntityByClassname( pEnt, "grenade" );
	}
}

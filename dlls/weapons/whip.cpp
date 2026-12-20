#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"

// Aynekko - weapon_whip

#define WHIP_RANGE 200
#define WHIP_RANGE_PRIMARY 70

//#define WHIP_DEBUG_MSG

static const char *const pSndPrimary = "weapons/whip_strike1.wav";
static const char *const pSndSecondary = "weapons/whip_strike2.wav";

enum whip_animations_e
{
	ANIM_WHIP_IDLE = 0,
	ANIM_WHIP_DRAW,
	ANIM_WHIP_HOLSTER,
	ANIM_WHIP_WINDUP,
	ANIM_WHIP_LOOP,
	ANIM_WHIP_PRIMARY_ATTACK,
	ANIM_WHIP_GROUND_ATTACK
};

enum attack_state_e
{
	ATTACK_WHIP_IDLE = 0,
	ATTACK_WHIP_WINDUP,
	ATTACK_WHIP_LOOP
};

class CWhip : public CBasePlayerWeapon
{
public:
	using BaseClass = CBasePlayerWeapon;

#ifndef CLIENT_DLL
//	int Save( CSave &save ) override;
//	int Restore( CRestore &restore ) override;
//	static TYPEDESCRIPTION m_SaveData[];
#endif

	void Spawn() override;
	void Precache() override;
	void DoAttack();
	void DoSecondaryAttack();
	float time_counter;
	float accumulated_damage;
	int attack_state;
	float secondary_attack_delay;

	void PrimaryAttack() override;
	void SecondaryAttack() override;
	BOOL Deploy() override;
	void Holster( int skiplocal = 0 ) override;
	void WeaponIdle() override;

//	void GetWeaponData( weapon_data_t &data ) override;
//	void SetWeaponData( const weapon_data_t &data ) override;

	int GetItemInfo( ItemInfo *p ) override;

	BOOL UseDecrement() override
	{
#if defined( CLIENT_WEAPONS )
		return UTIL_DefaultUseDecrement();
#else
		return FALSE;
#endif
	}

//	float m_flBigSwingStart;
//	int m_iSwingMode;
//	int m_iSwing;
	TraceResult m_trHit;

private:
//	unsigned short m_usPipewrench;
	int m_iSpriteTexture;
};

#ifndef CLIENT_DLL
/*
TYPEDESCRIPTION	CWhip::m_SaveData[] =
{
	//	DEFINE_FIELD( CWhip, m_flBigSwingStart, FIELD_TIME ),
	//	DEFINE_FIELD( CWhip, m_iSwing, FIELD_INTEGER ),
	//	DEFINE_FIELD( CWhip, m_iSwingMode, FIELD_INTEGER ),
};

IMPLEMENT_SAVERESTORE( CWhip, CWhip::BaseClass );
*/
#endif

LINK_ENTITY_TO_CLASS( weapon_whip, CWhip );

int CWhip::GetItemInfo( ItemInfo *p )
{
	p->pszAmmo1 = nullptr;
	p->iMaxAmmo1 = WEAPON_NOCLIP;
	p->pszName = STRING( pev->classname );
	p->pszAmmo2 = nullptr;
	p->iMaxAmmo2 = WEAPON_NOCLIP;
	p->iMaxClip = WEAPON_NOCLIP;
	p->iSlot = 0;
	p->iPosition = 2;
	p->iId = m_iId = WEAPON_WHIP;
	p->iWeight = WHIP_WEIGHT;

	return true;
}

void CWhip::Spawn()
{
	pev->classname = MAKE_STRING( "weapon_whip" );
	Precache();
	m_iId = WEAPON_WHIP;
	SET_MODEL( edict(), "models/w_whip.mdl" );
	m_iClip = WEAPON_NOCLIP;

	FallInit();
}

void CWhip::Precache()
{
	PRECACHE_MODEL( "models/v_whip.mdl" );
	PRECACHE_MODEL( "models/w_whip.mdl" );
//	PRECACHE_MODEL( "models/p_whip.mdl" ); // no such model
	PRECACHE_SOUND( pSndPrimary );
	PRECACHE_SOUND( pSndSecondary );
	m_iSpriteTexture = PRECACHE_MODEL( "sprites/shockwave.spr" );
}

BOOL CWhip::Deploy()
{
	m_flNextPrimaryAttack = GetNextAttackDelay( 0.15 );
	m_flNextSecondaryAttack = GetNextAttackDelay( 0.15 );
	attack_state = ATTACK_WHIP_IDLE;
	time_counter = 0;
	accumulated_damage = 0;
	m_flTimeWeaponIdle = gpGlobals->time + 1;
	return DefaultDeploy( "models/v_whip.mdl", "models/p_fists.mdl", ANIM_WHIP_DRAW, "crowbar" );
}

void CWhip::Holster( int skiplocal )
{
	m_pPlayer->m_flNextAttack = UTIL_WeaponTimeBase() + 0.5;
	SendWeaponAnim( ANIM_WHIP_HOLSTER );
}

// works similarly to fists, as follow: primary attack button is held; as soon as it let go, weaponidle kicks in and runs DoAttack
// secondary attack does plain attack without WeaponIdle trickery.
void CWhip::PrimaryAttack()
{
	if( attack_state == ATTACK_WHIP_IDLE )
	{
		accumulated_damage = 1.0f;
		attack_state = ATTACK_WHIP_WINDUP;
		SendWeaponAnim( ANIM_WHIP_WINDUP );
	}

	time_counter += gpGlobals->frametime;
	if( accumulated_damage < gSkillData.whip1dmg )
		accumulated_damage += gpGlobals->frametime * time_counter * 5.0f; // wind up damage
	else
		accumulated_damage = gSkillData.whip1dmg;
#ifdef WHIP_DEBUG_MSG
	ALERT( at_console, "whip accumulated_damage %.2f\n", accumulated_damage );
#endif
	if( time_counter > 1.0f )
	{
		if( attack_state == ATTACK_WHIP_WINDUP )
		{
			attack_state = ATTACK_WHIP_LOOP;
			SendWeaponAnim( ANIM_WHIP_LOOP );
		}
	}

	m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + 0.25f; // when actual attack happens
	m_flNextSecondaryAttack = GetNextAttackDelay( 0.35f ); // delay a bit to let the attack happen
	secondary_attack_delay = 0.0f;
}

void CWhip::SecondaryAttack()
{
	CLIENT_COMMAND( m_pPlayer->edict(), "-attack2\n" );

	SendWeaponAnim( ANIM_WHIP_GROUND_ATTACK );

	attack_state = ATTACK_WHIP_IDLE;
	time_counter = 0;
	m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + 1;
	m_pPlayer->m_iWeaponVolume = NORMAL_GUN_VOLUME;
//	EMIT_SOUND_DYN( ENT( m_pPlayer->pev ), CHAN_WEAPON, pSndSecondary, 1, ATTN_NORM, 0, RANDOM_LONG( 95, 105 ) );

	// player "shoot" animation
	m_pPlayer->SetAnimation( PLAYER_ATTACK1 );

#ifdef WHIP_DEBUG_MSG
	ALERT( at_console, "RMB pressed!\n" );
#endif

	secondary_attack_delay = UTIL_WeaponTimeBase() + 0.3f; // when actual attack happens

	m_flNextPrimaryAttack = GetNextAttackDelay( 1.0 );
	m_flNextSecondaryAttack = GetNextAttackDelay( 1.0 );
}

void CWhip::WeaponIdle()
{
#ifndef CLIENT_DLL
	if( !m_pPlayer )
		return;

	DoSecondaryAttack();

	if( m_flTimeWeaponIdle > UTIL_WeaponTimeBase() )
		return;

	if( !attack_state )
	{
		SendWeaponAnim( ANIM_WHIP_IDLE );
		attack_state = ATTACK_WHIP_IDLE;
	}

	DoAttack();

#endif // !CLIENT_DLL
}

// whip primary attack
void CWhip::DoAttack()
{
#ifndef CLIENT_DLL
	if( !attack_state || attack_state == ATTACK_WHIP_IDLE )
		return;

#ifdef WHIP_DEBUG_MSG
	ALERT( at_console, "DoAttack()\n" );
#endif

	// setup damage values
	const int Damage = accumulated_damage;
	if( Damage <= 0 )
		ALERT( at_console, "ERROR: Zero damage for whip attack 1!" );

	TraceResult tr;

	UTIL_MakeVectors( m_pPlayer->pev->v_angle );
	Vector vecSrc = m_pPlayer->GetGunPosition();
	Vector vecEnd = vecSrc + gpGlobals->v_forward * WHIP_RANGE;

	UTIL_TraceLine( vecSrc, vecEnd, dont_ignore_monsters, ENT( m_pPlayer->pev ), &tr );

	/*
	if( tr.flFraction >= 1.0 )
	{
		UTIL_TraceHull( vecSrc, vecEnd, dont_ignore_monsters, head_hull, ENT( m_pPlayer->pev ), &tr );
		if( tr.flFraction < 1.0 )
		{
			// Calculate the point of intersection of the line (or hull) and the object we hit
			// This is and approximation of the "best" intersection
			CBaseEntity *pHit = CBaseEntity::Instance( tr.pHit );
			if( !pHit || pHit->IsBSPModel() )
				FindHullIntersection( vecSrc, tr, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX, m_pPlayer->edict() );
			vecEnd = tr.vecEndPos;	// This is the point on the actual surface (the hull could have hit space)
		}
	}
	*/

	m_pPlayer->m_iWeaponVolume = NORMAL_GUN_VOLUME;
	SendWeaponAnim( ANIM_WHIP_PRIMARY_ATTACK );
	// player "shoot" animation
	m_pPlayer->SetAnimation( PLAYER_ATTACK1 );

//	EMIT_SOUND_DYN( ENT( m_pPlayer->pev ), CHAN_WEAPON, pSndPrimary, 1, ATTN_NORM, 0, RANDOM_LONG( 95, 105 ) );

	if( tr.flFraction >= 1.0 )
	{
		// miss
	}
	else // hit something
	{
		// screen shake ?
	//	UTIL_ScreenShake( m_pPlayer->pev->origin, 0.01, 100, 0.5, 300 );

		// hit
		CBaseEntity *pEntity = tr.pHit ? CBaseEntity::Instance( tr.pHit ) : nullptr;
		bool bHitWorld = true;

		if( pEntity )
		{
#ifdef WHIP_DEBUG_MSG
			ALERT( at_console, "Whip primary attack - hit %s!\n", STRING( pEntity->pev->classname ) );
#endif
			ClearMultiDamage();
			pEntity->TraceAttack( m_pPlayer->pev, Damage, gpGlobals->v_forward, &tr, DMG_CLUB | DMG_NEVERGIB | DMG_WHIP );
			ApplyMultiDamage( m_pPlayer->pev, m_pPlayer->pev );

			if( pEntity->pev->flags & FL_MONSTER )
			{
				bHitWorld = false;
				if( pEntity->IsAlive() && pEntity->Classify() != CLASS_NONE && pEntity->Classify() != CLASS_MACHINE )
				{
					// apply small flinch to them
					CBaseMonster *pNPC = pEntity->MyMonsterPointer();
					pNPC->ChangeSchedule( pNPC->GetScheduleOfType( SCHED_SMALL_FLINCH ) );
				}
			}

			if( bHitWorld )
			{
				// if we didn't hit any NPC directly, try to find any NPCs or items in a small radius, and hit them
				Vector vecHitPos = tr.vecEndPos;
				vecHitPos.z += 1.0f;
				while( (pEntity = UTIL_FindEntityInSphere( pEntity, vecHitPos, WHIP_RANGE_PRIMARY )) != nullptr )
				{
					if( pEntity == m_pPlayer )
						continue;

					#ifdef WHIP_DEBUG_MSG
					ALERT( at_console, "Whip primary attack - hit %s!\n", STRING( pEntity->pev->classname ) );
					#endif

					// this is not optimal, but this way I can detect if it's an item/weapon
					if( pEntity->pev->movetype == MOVETYPE_TOSS && pEntity->pev->solid == SOLID_TRIGGER )
					{
						const Vector vecDir = (pEntity->pev->origin - vecSrc).Normalize();
						pEntity->pev->velocity.x = -vecDir.x * 200.0f;
						pEntity->pev->velocity.y = -vecDir.y * 200.0f;
						pEntity->pev->velocity.z = 200.0f;
						#ifdef WHIP_DEBUG_MSG
						ALERT( at_console, "Whip: %s velocity %.2f %.2f %.2f\n", STRING(pEntity->pev->classname), pEntity->pev->velocity.x, pEntity->pev->velocity.y, pEntity->pev->velocity.z );
						#endif
					}
					else if( pEntity->pev->takedamage != DAMAGE_NO )
					{
						Vector vecSpot = pEntity->BodyTarget( vecSrc );
						UTIL_TraceLine( vecSrc, vecSpot, dont_ignore_monsters, ENT( m_pPlayer->pev ), &tr );

						if( tr.flFraction == 1.0 || tr.pHit == pEntity->edict() )
						{
							// the explosion can 'see' this entity, so hurt them!
							// ALERT( at_console, "hit %s\n", STRING( pEntity->pev->classname ) );
							const Vector vecDir = (tr.vecEndPos - vecSrc).Normalize();
							if( tr.flFraction != 1.0 )
							{
								ClearMultiDamage();
								pEntity->TraceAttack( m_pPlayer->pev, gSkillData.whip2dmg, vecDir, &tr, DMG_CLUB | DMG_NEVERGIB | DMG_WHIP );
								ApplyMultiDamage( m_pPlayer->pev, m_pPlayer->pev );
							}
							else
							{
								pEntity->TakeDamage( m_pPlayer->pev, m_pPlayer->pev, gSkillData.whip2dmg, DMG_CLUB | DMG_NEVERGIB | DMG_WHIP );
							}

							if( !pEntity->IsBSPModel() && pEntity->pev->flags & FL_MONSTER ) // aynekko: throw NPCs from the bombs
							{
								pEntity->pev->velocity.x = vecDir.x * WHIP_RANGE * 2.0f; // added x2 as an attempt to battle the friction. They actually suppose to move only WHIP_RANGE units
								pEntity->pev->velocity.y = vecDir.y * WHIP_RANGE * 2.0f;
								//	pEntity->pev->velocity.z = 250.0f;

									// apply small flinch to them
								CBaseMonster *pNPC = pEntity->MyMonsterPointer();
								pNPC->ChangeSchedule( pNPC->GetScheduleOfType( SCHED_SMALL_FLINCH ) );
							}
						}
					}
				}
			}
		}

		
		// play texture hit sound
		/*
		if( bHitWorld )
		{
			float fvolbar = TEXTURETYPE_PlaySound( &tr, vecSrc, vecSrc + (vecEnd - vecSrc) * 2, BULLET_PLAYER_CROWBAR );

			if( g_pGameRules->IsMultiplayer() )
			{
				// override the volume here, cause we don't play texture sounds in multiplayer, 
				// and fvolbar is going to be 0 from the above call.

				fvolbar = 1;
			}

			if( bHeavyAttack )
				EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_ITEM, "weapons/melee_bighit.wav", fvolbar, ATTN_NORM, 0, 98 + RANDOM_LONG( 0, 3 ) );
			else
				EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_ITEM, "weapons/melee_hit.wav", fvolbar, ATTN_NORM, 0, 98 + RANDOM_LONG( 0, 3 ) );

			// delay the decal a bit
			m_trHit = tr;
		}
		*/

		//RENDERERS START
		DecalGunshot( &m_trHit, BULLET_PLAYER_CROWBAR, vecSrc, vecEnd );
		//RENDERERS END
	}

	m_flNextPrimaryAttack = GetNextAttackDelay( 0.25 );
	m_flNextSecondaryAttack = GetNextAttackDelay( 0.25 );

	attack_state = ATTACK_WHIP_IDLE;
	time_counter = 0;
	m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + 1;
#ifdef WHIP_DEBUG_MSG
	ALERT( at_console, "DID ATTACK!\n" );
#endif
#endif
}

void CWhip::DoSecondaryAttack( void )
{
	if( secondary_attack_delay <= 0.0f )
		return;

	if( gpGlobals->time < secondary_attack_delay )
		return;

	secondary_attack_delay = 0.0f;

	// setup damage values
	const int Damage = gSkillData.whip2dmg;
	if( !Damage )
		ALERT( at_console, "ERROR: Zero damage for whip attack 2!" );

	TraceResult tr;
	UTIL_MakeVectors( m_pPlayer->pev->v_angle );
	Vector vecSrc = m_pPlayer->GetGunPosition();
	Vector vecEnd = vecSrc + gpGlobals->v_forward * WHIP_RANGE;
	UTIL_TraceLine( vecSrc, vecEnd, dont_ignore_monsters, ENT( m_pPlayer->pev ), &tr );

	if( tr.flFraction >= 1.0 )
	{
		// miss
	}
	else if( tr.pHit )// hit something
	{
		// screen shake
		UTIL_ScreenShake( m_pPlayer->pev->origin, 0.001f, 100, 0.5, 300 );

		//RENDERERS START
		DecalGunshot( &m_trHit, BULLET_PLAYER_CROWBAR, vecSrc, vecEnd );
		//RENDERERS END

		CBaseEntity *pEntity = NULL;
		Vector vecSpot;

		vecSrc = tr.vecEndPos; // change source to where the whip landed
		vecSrc.z += 1.0f;

		// blast circle
		MESSAGE_BEGIN( MSG_PAS, SVC_TEMPENTITY, vecSrc );
		WRITE_BYTE( TE_BEAMCYLINDER );
		WRITE_COORD( vecSrc.x );
		WRITE_COORD( vecSrc.y );
		WRITE_COORD( vecSrc.z + 16 );
		WRITE_COORD( vecSrc.x );
		WRITE_COORD( vecSrc.y );
		WRITE_COORD( vecSrc.z + 16 + WHIP_RANGE / .2 ); // reach damage radius over .3 seconds
		WRITE_SHORT( m_iSpriteTexture );
		WRITE_BYTE( 0 ); // startframe
		WRITE_BYTE( 0 ); // framerate
		WRITE_BYTE( 2 ); // life
		WRITE_BYTE( 4 ); // width
		WRITE_BYTE( 0 ); // noise
		WRITE_BYTE( 100 ); // r
		WRITE_BYTE( 100 ); // g
		WRITE_BYTE( 100 ); // b
		WRITE_BYTE( 200 ); //brightness
		WRITE_BYTE( 0 ); // speed
		MESSAGE_END();

		// for this attack, we don't care what we hit
		// the attack is "explosion"-style
		// find NPCs in the radius, trace to them and apply damage and velocity
		while( (pEntity = UTIL_FindEntityInSphere( pEntity, vecSrc, WHIP_RANGE )) != nullptr )
		{
			if( pEntity == m_pPlayer )
				continue;

			if( pEntity->pev->takedamage != DAMAGE_NO )
			{
				vecSpot = pEntity->BodyTarget( vecSrc );
				UTIL_TraceLine( vecSrc, vecSpot, dont_ignore_monsters, ENT( m_pPlayer->pev ), &tr );

				if( tr.flFraction == 1.0 || tr.pHit == pEntity->edict() )
				{
					// the explosion can 'see' this entity, so hurt them!
					// ALERT( at_console, "hit %s\n", STRING( pEntity->pev->classname ) );
					const Vector vecDir = (tr.vecEndPos - vecSrc).Normalize();
					if( tr.flFraction != 1.0 )
					{
						ClearMultiDamage();
						pEntity->TraceAttack( m_pPlayer->pev, gSkillData.whip2dmg, vecDir, &tr, DMG_CLUB | DMG_NEVERGIB | DMG_WHIP );
						ApplyMultiDamage( m_pPlayer->pev, m_pPlayer->pev );
					}
					else
					{
						pEntity->TakeDamage( m_pPlayer->pev, m_pPlayer->pev, gSkillData.whip2dmg, DMG_CLUB | DMG_NEVERGIB | DMG_WHIP );
					}

					if( !pEntity->IsBSPModel() && pEntity->pev->flags & FL_MONSTER ) // aynekko: throw NPCs from the bombs
					{
						pEntity->pev->velocity.x = vecDir.x * WHIP_RANGE * 2.0f; // added x2 as an attempt to battle the friction. They actually suppose to move only WHIP_RANGE units
						pEntity->pev->velocity.y = vecDir.y * WHIP_RANGE * 2.0f;
						//	pEntity->pev->velocity.z = 250.0f;

							// apply small flinch to them
						CBaseMonster *pNPC = pEntity->MyMonsterPointer();
						pNPC->ChangeSchedule( pNPC->GetScheduleOfType( SCHED_SMALL_FLINCH ) );
					}
				}
			}
		}
	}
}
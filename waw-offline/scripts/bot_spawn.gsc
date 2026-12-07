// Adds test clients for the Black Ops engine bot AI (codxe bot_brain.cpp, sv_botBrain 1).
// Black Ops equivalent: maps/mp/gametypes/_bot.gsc (init, bot_set_difficulty, bot_spawn_think).
//
// Settings come from the System Link menu (ui_mp.ff "ui_mp_final11"):
//   bo_e  ENEMIES  "OFF" or 1..9   size of the enemy team                     (menu default 1)
//   bo_f  FRIENDS  "OFF" or 2..10  size of your team, you included            (menu default 9)
//   bo_d  DIFFICULTY  EASY | REGULAR | HARD | VETERAN                          (menu default REGULAR)
// Same meaning as Black Ops' bot_enemies / bot_friends / bot_difficulty (combat training).

init()
{
	setdvar( "sv_botBrain", "1" );
	if ( getdvar( "bot_personality" ) == "" )
		setdvar( "bot_personality", "1" );
	level thread bot_watch_connects();
	if ( getdvar( "bo_d" ) == "" )
		setdvar( "bo_d", "REGULAR" );

	bot_set_difficulty( menu_difficulty() );

	// bots stay for the whole match; don't add more on round restarts (Black Ops game["bots_spawned"])
	if ( isdefined( game[ "bots_spawned" ] ) )
		return;

	level thread add_bots();
}

// menu value -> Black Ops difficulty name
menu_difficulty()
{
	d = getdvar( "bo_d" );
	if ( d == "EASY" )
		return "easy";
	if ( d == "HARD" )
		return "hard";
	if ( d == "VETERAN" )
		return "fu";
	return "normal";
}

// "OFF" / "" -> 0
menu_count( dvar )
{
	v = getdvar( dvar );
	if ( v == "" || v == "OFF" )
		return 0;
	return getdvarint( dvar );
}

human_count( team )
{
	n = 0;
	players = getentarray( "player", "classname" );
	for ( i = 0; i < players.size; i++ )
	{
		player = players[ i ];
		if ( isdefined( player.pers[ "isBot" ] ) )
			continue;
		if ( team != "any" && ( !isdefined( player.pers[ "team" ] ) || player.pers[ "team" ] != team ) )
			continue;
		n++;
	}
	return n;
}

// Black Ops bot_set_difficulty, values copied from the BO1 script
bot_set_difficulty( difficulty )
{
	if ( difficulty == "fu" )
	{
		setdvar( "sv_botMinDeathTime", "250" );
		setdvar( "sv_botMaxDeathTime", "500" );
		setdvar( "sv_botMinFireTime", "100" );
		setdvar( "sv_botMaxFireTime", "300" );
		setdvar( "sv_botYawSpeed", "14" );
		setdvar( "sv_botYawSpeedAds", "14" );
		setdvar( "sv_botPitchUp", "-5" );
		setdvar( "sv_botPitchDown", "10" );
		setdvar( "sv_botFov", "160" );
		setdvar( "sv_botMinAdsTime", "3000" );
		setdvar( "sv_botMaxAdsTime", "5000" );
		setdvar( "sv_botMinCrouchTime", "100" );
		setdvar( "sv_botMaxCrouchTime", "400" );
		setdvar( "sv_botTargetLeadBias", "2" );
		setdvar( "sv_botMinReactionTime", "30" );
		setdvar( "sv_botMaxReactionTime", "100" );
		setdvar( "sv_botStrafeChance", "1" );
		setdvar( "sv_botMinStrafeTime", "3000" );
		setdvar( "sv_botMaxStrafeTime", "6000" );
		setdvar( "scr_help_dist", "512" );
	}
	else if ( difficulty == "hard" )
	{
		setdvar( "sv_botMinDeathTime", "250" );
		setdvar( "sv_botMaxDeathTime", "500" );
		setdvar( "sv_botMinFireTime", "400" );
		setdvar( "sv_botMaxFireTime", "600" );
		setdvar( "sv_botYawSpeed", "8" );
		setdvar( "sv_botYawSpeedAds", "10" );
		setdvar( "sv_botPitchUp", "-5" );
		setdvar( "sv_botPitchDown", "10" );
		setdvar( "sv_botFov", "100" );
		setdvar( "sv_botMinAdsTime", "3000" );
		setdvar( "sv_botMaxAdsTime", "5000" );
		setdvar( "sv_botMinCrouchTime", "100" );
		setdvar( "sv_botMaxCrouchTime", "400" );
		setdvar( "sv_botTargetLeadBias", "2" );
		setdvar( "sv_botMinReactionTime", "400" );
		setdvar( "sv_botMaxReactionTime", "700" );
		setdvar( "sv_botStrafeChance", "0.9" );
		setdvar( "sv_botMinStrafeTime", "3000" );
		setdvar( "sv_botMaxStrafeTime", "6000" );
		setdvar( "scr_help_dist", "384" );
	}
	else if ( difficulty == "easy" )
	{
		setdvar( "sv_botMinDeathTime", "1000" );
		setdvar( "sv_botMaxDeathTime", "2000" );
		setdvar( "sv_botMinFireTime", "900" );
		setdvar( "sv_botMaxFireTime", "1000" );
		setdvar( "sv_botYawSpeed", "2" );
		setdvar( "sv_botYawSpeedAds", "2.5" );
		setdvar( "sv_botPitchUp", "-20" );
		setdvar( "sv_botPitchDown", "40" );
		setdvar( "sv_botFov", "50" );
		setdvar( "sv_botMinAdsTime", "3000" );
		setdvar( "sv_botMaxAdsTime", "5000" );
		setdvar( "sv_botMinCrouchTime", "4000" );
		setdvar( "sv_botMaxCrouchTime", "6000" );
		setdvar( "sv_botTargetLeadBias", "8" );
		setdvar( "sv_botMinReactionTime", "1200" );
		setdvar( "sv_botMaxReactionTime", "1600" );
		setdvar( "sv_botStrafeChance", "0.1" );
		setdvar( "sv_botMinStrafeTime", "3000" );
		setdvar( "sv_botMaxStrafeTime", "6000" );
		setdvar( "scr_help_dist", "256" );
	}
	else
	{
		setdvar( "sv_botMinDeathTime", "500" );
		setdvar( "sv_botMaxDeathTime", "1000" );
		setdvar( "sv_botMinFireTime", "600" );
		setdvar( "sv_botMaxFireTime", "800" );
		setdvar( "sv_botYawSpeed", "4" );
		setdvar( "sv_botYawSpeedAds", "5" );
		setdvar( "sv_botPitchUp", "-10" );
		setdvar( "sv_botPitchDown", "20" );
		setdvar( "sv_botFov", "70" );
		setdvar( "sv_botMinAdsTime", "3000" );
		setdvar( "sv_botMaxAdsTime", "5000" );
		setdvar( "sv_botMinCrouchTime", "2000" );
		setdvar( "sv_botMaxCrouchTime", "4000" );
		setdvar( "sv_botTargetLeadBias", "4" );
		setdvar( "sv_botMinReactionTime", "800" );
		setdvar( "sv_botMaxReactionTime", "1200" );
		setdvar( "sv_botStrafeChance", "0.6" );
		setdvar( "sv_botMinStrafeTime", "3000" );
		setdvar( "sv_botMaxStrafeTime", "6000" );
		setdvar( "scr_help_dist", "256" );
	}
}

add_bots()
{
	// wait for the host before adding bots (Black Ops bot_wait_for_host)
	host = undefined;
	while ( !isdefined( host ) )
	{
		players = getentarray( "player", "classname" );
		for ( i = 0; i < players.size; i++ )
		{
			if ( players[ i ] ishost() )
			{
				host = players[ i ];
				break;
			}
		}
		wait 0.5;
	}
	while ( !isdefined( host.pers[ "team" ] ) || ( host.pers[ "team" ] != "axis" && host.pers[ "team" ] != "allies" ) )
		wait 0.5;

	hostTeam = host.pers[ "team" ];
	otherTeam = "axis";
	if ( hostTeam == "axis" )
		otherTeam = "allies";

	if ( level.teamBased )
	{
		// Each menu count is a team size, including humans already assigned to that side.
		friends = menu_count( "bo_f" ) - human_count( hostTeam );
		if ( friends < 0 )
			friends = 0;
		enemies = menu_count( "bo_e" ) - human_count( otherTeam );
	}
	else
	{
		friends = 0;
		enemies = menu_count( "bo_e" ) - human_count( "any" ) + 1;
	}
	if ( enemies < 0 )
		enemies = 0;

	game[ "bots_spawned" ] = 1;

	for ( i = 0; i < enemies; i++ )
	{
		add_bot( otherTeam );
		wait 0.5;
	}
	for ( i = 0; i < friends; i++ )
	{
		add_bot( hostTeam );
		wait 0.5;
	}
}

add_bot( team )
{
	bot = addtestclient();
	if ( !isdefined( bot ) )
		return;
	bot.pers[ "isBot" ] = true;
	bot thread bot_join( team );
}

// pick team and class through the normal menus (Black Ops bot_spawn_think)
bot_join( team )
{
	self endon( "disconnect" );

	while ( !isdefined( self.pers[ "team" ] ) )
		wait 0.05;
	wait 0.5;

	// Ranked auto-assign can put a new bot on the other side before this thread runs.
	if ( level.teamBased && self.pers[ "team" ] != team )
	{
		if ( team == "axis" )
			self [[level.axis]]();
		else
			self [[level.allies]]();
	}

	for ( ;; )
	{
		if ( self.pers[ "team" ] != "axis" && self.pers[ "team" ] != "allies" )
		{
			if ( level.teamBased )
				self notify( "menuresponse", game[ "menu_team" ], team );
			else
				self notify( "menuresponse", game[ "menu_team" ], "autoassign" );
		}
		wait 0.5;

		if ( !isdefined( self.class ) || !maps\mp\gametypes\_globallogic::isValidClass( self.class ) )
		{
			classes = [];
			classes[ 0 ] = "assault_mp";
			classes[ 1 ] = "specops_mp";
			classes[ 2 ] = "heavygunner_mp";
			self notify( "menuresponse", game[ "menu_changeclass" ], classes[ randomint( classes.size ) ] );
		}
		wait 1;
	}
}

// Black Ops _bot.gsc bot_damage_callback: a bot that is hit calls nearby teammates, then remembers who hit it. The
// native bot brain (botSetAttacker) turns on that player when its current enemy is out of sight.
// Called from CodeCallback_PlayerDamage before the normal damage code.
// PORT: only players count as attackers (the native side ignores anything else).
bot_damage_callback( eAttacker, iDamage, sMeansOfDeath, sWeapon, eInflictor, sHitLoc )
{
	if ( !isdefined( self ) || !isalive( self ) )
		return;
	if ( !isdefined( self.pers ) || !isdefined( self.pers[ "isBot" ] ) )
		return;
	if ( sMeansOfDeath == "MOD_FALLING" || sMeansOfDeath == "MOD_SUICIDE" )
		return;
	if ( !isdefined( eInflictor ) && !isdefined( eAttacker ) )
		return;
	if ( !isdefined( eInflictor ) )
		eInflictor = eAttacker;
	if ( isdefined( eInflictor.classname ) && eInflictor.classname == "script_vehicle" )
		return;
	if ( isdefined( eAttacker ) && isplayer( eAttacker ) && eAttacker != self )
	{
		if ( getdvarint( "bot_log" ) == 1 )
			self thread bot_log_shot( eAttacker );
		self bot_cry_for_help( eAttacker );
		self botsetattacker( eAttacker );
	}
}

// Black Ops bot_cry_for_help: team modes only, once a second; each living teammate bot within scr_help_dist has a
// 50% chance to come.
bot_cry_for_help( attacker )
{
	if ( !level.teamBased )
		return;
	if ( !isdefined( attacker.pers[ "team" ] ) || attacker.pers[ "team" ] == self.pers[ "team" ] )
		return;
	if ( isdefined( self.help_time ) && gettime() - self.help_time < 1000 )
		return;
	self.help_time = gettime();

	players = level.players;
	dist = getdvarint( "scr_help_dist" );
	helpers = 0;
	for ( i = 0; i < players.size; i++ )
	{
		player = players[ i ];
		if ( !isdefined( player.pers[ "isBot" ] ) )
			continue;
		if ( !isalive( player ) )
			continue;
		if ( player == self )
			continue;
		if ( player.pers[ "team" ] != self.pers[ "team" ] )
			continue;
		if ( distancesquared( self.origin, player.origin ) > dist * dist )
			continue;
		if ( randomint( 100 ) < 50 )
		{
			player thread bot_find_attacker( attacker );
			helpers++;
			if ( randomint( 100 ) > 70 )
				break;
		}
	}
	if ( helpers > 0 )
		bot_log( "help", "t=" + gettime() + " " + self.name + " called, " + helpers + " coming" );
}

// Black Ops bot_find_attacker: walk 128 units toward the attacker for one second.
bot_find_attacker( attacker )
{
	self endon( "death" );
	self endon( "disconnect" );

	if ( !isdefined( attacker ) || !isalive( attacker ) )
		return;

	dir = vectornormalize( attacker.origin - self.origin );
	goal = self.origin + ( dir[ 0 ] * 128, dir[ 1 ] * 128, 50 );
	self botsetscriptgoal( goal, 128 );
	wait 1;
	self botclearscriptgoal();
}

// ---- loadouts -------------------------------------------------------------------------------------------------------
// Black Ops bot_give_loadout: a new random loadout every spawn, limited by the bot's level.
bot_watch_connects()
{
	for ( ;; )
	{
		level waittill( "connected", player );
		player thread bot_loadout_think();
	}
}

bot_loadout_think()
{
	self endon( "disconnect" );

	wait 0.05;
	if ( !isdefined( self.pers[ "isBot" ] ) )
		return;

	for ( ;; )
	{
		self waittill( "spawned_player" );
		if ( isdefined( level.oldschool ) && level.oldschool )
			continue;
		self bot_give_loadout();
		self thread bot_streak_handback();
		self thread bot_weapon_think();
		self thread bot_secondary_think();
		self thread bot_item_think();
		self thread bot_ammo_think();
		self thread bot_personality_think();
		self thread bot_objective_think();
		self thread bot_use_think();
		self thread bot_killstreak_think();
		self thread bot_dogs_think();
	}
}

// Black Ops bot_set_rank: bots sit around the host's level (WaW levels 1..65)
bot_level()
{
	if ( isdefined( self.pers[ "botLevel" ] ) )
		return self.pers[ "botLevel" ];

	base = 10;
	players = level.players;
	for ( i = 0; i < players.size; i++ )
	{
		if ( !isdefined( players[ i ].pers[ "isBot" ] ) && isdefined( players[ i ].pers[ "rank" ] ) )
		{
			base = players[ i ].pers[ "rank" ] + 1;
			break;
		}
	}
	lvl = base + randomintrange( -10, 11 );
	if ( lvl < 1 )
		lvl = 1;
	if ( lvl > 65 )
		lvl = 65;
	self.pers[ "botLevel" ] = lvl;
	return lvl;
}

// "name level name level ..." -> a random name this level has unlocked
bot_pick( list, lvl )
{
	t = strtok( list, " " );
	names = [];
	for ( i = 0; i + 1 < t.size; i += 2 )
	{
		if ( int( t[ i + 1 ] ) <= lvl )
			names[ names.size ] = t[ i ];
	}
	return names[ randomint( names.size ) ];
}

// only weapons the game has precached
bot_weapon_exists( weapon )
{
	for ( i = 0; i < level.weaponlist.size; i++ )
	{
		if ( level.weaponlist[ i ] == weapon )
			return true;
	}
	return false;
}

// attachment with a chance of level / 65 (Black Ops: rank / maxRank)
bot_random_weapon( ref, lvl )
{
	if ( randomint( 65 ) < lvl )
	{
		atts = strtok( tablelookup( "mp/statstable.csv", 4, ref, 8 ), " " );
		if ( atts.size > 0 )
		{
			weapon = ref + "_" + atts[ randomint( atts.size ) ] + "_mp";
			if ( bot_weapon_exists( weapon ) )
				return weapon;
		}
	}
	return ref + "_mp";
}

bot_give_loadout()
{
	self.botItem = undefined;
	lvl = self bot_level();

	primaryRef = bot_pick( "thompson 1 svt40 1 springfield 1 shotgun 1 type99lmg 1 type99rifle 4 bar 4 gewehr43 7 mp40 10 dp28 13 m1garand 17 mosinrifle 21 type100smg 25 doublebarreledshotgun 29 mg42 33 stg44 37 kar98k 41 fg42 45 ppsh 53 ptrs41 57 30cal 61 m1carbine 65", lvl );
	sidearmRef = bot_pick( "colt 1 nambu 1 walther 1 tokarev 21 357magnum 49", lvl );
	primary = bot_random_weapon( primaryRef, lvl );
	sidearm = sidearmRef + "_mp";

	// keep the class weapons if anything is missing
	if ( !bot_weapon_exists( primary ) || !bot_weapon_exists( sidearm ) )
	{
		self.botPrimary = undefined;
		bot_log( "loadout", "t=" + gettime() + " " + self.name + " MISSING " + primary + " / " + sidearm );
		return;
	}

	// take the class weapons, but never an objective item (Search and Destroy / Sabotage bomb) or an earned killstreak:
	// the game hands the killstreak back at spawn before this runs
	held = self getweaponslist();
	for ( i = 0; i < held.size; i++ )
	{
		w = held[ i ];
		if ( issubstr( w, "briefcase" ) || w == "radar_mp" || w == "artillery_mp" || w == "dogs_mp" )
			continue;
		self takeweapon( w );
	}

	self giveweapon( sidearm );
	self giveweapon( primary );
	self setspawnweapon( primary );
	self switchtoweapon( primary );
	self.botPrimary = primary;
	self.botSidearm = sidearm;
	self.pers[ "primaryWeapon" ] = primaryRef;

	frag = bot_pick( "frag_grenade 1 sticky_grenade 1", lvl ) + "_mp";
	if ( bot_weapon_exists( frag ) )
	{
		self giveweapon( frag );
		self setweaponammoclip( frag, 1 );
		self switchtooffhand( frag );
	}
	special = bot_pick( "m8_white_smoke 1 tabun_gas 1 signal_flare 1 molotov 10", lvl ) + "_mp";
	if ( bot_weapon_exists( special ) )
	{
		self setoffhandsecondaryclass( "smoke" );
		self giveweapon( special );
		self setweaponammoclip( special, 1 );
	}

	// two random perks (Black Ops gives bots random tier 2 and tier 3 perks)
	self.specialty = [];
	self.specialty[ 0 ] = bot_pick( "specialty_bulletdamage 1 specialty_explosivedamage 1 specialty_flakjacket 1 specialty_gas_mask 1 specialty_armorvest 4 specialty_gpsjammer 12 specialty_fastreload 28 specialty_rof 36", lvl );
	self.specialty[ 1 ] = bot_pick( "specialty_longersprint 1 specialty_bulletaccuracy 1 specialty_bulletpenetration 1 specialty_fireproof 48 specialty_quieter 52 specialty_holdbreath 60 specialty_reconnaissance 64", lvl );
	self clearperks();
	if ( getdvarint( "scr_game_perks" ) )
	{
		self setperk( self.specialty[ 0 ] );
		self setperk( self.specialty[ 1 ] );
	}

	self bot_give_item();

	bot_log( "loadout", "t=" + gettime() + " " + self.name + " lvl=" + lvl + " " + primary + " " + sidearm + " " + frag + " " + special + " " + self.specialty[ 0 ] + " " + self.specialty[ 1 ] + " item=" + self bot_item_name() );
}

// ---- perk 1 weapons ----------------------------------------------------------------------------------------------------
// The class "inventory" weapons (flamethrower, bazooka, satchel charge) are given to roughly one spawn in four, the way the
// game gives them to a player with that perk 1 (extra weapon in action slot 3). The use logic below only runs for a bot that
// spawned with one. Not in Black Ops (WaW only).
bot_item_name()
{
	if ( !isdefined( self.botItem ) )
		return "none";
	return self.botItem;
}

bot_give_item()
{
	if ( randomint( 100 ) >= 25 )
		return;

	list = [];
	refs = [];
	refs[ 0 ] = "m2_flamethrower_mp";
	refs[ 1 ] = "bazooka_mp";
	refs[ 2 ] = "satchel_charge_mp";
	for ( i = 0; i < refs.size; i++ )
	{
		if ( bot_weapon_exists( refs[ i ] ) )
			list[ list.size ] = refs[ i ];
	}
	if ( list.size == 0 )
		return;

	item = list[ randomint( list.size ) ];
	self giveweapon( item );
	if ( self getammocount( item ) <= 0 )
		self givemaxammo( item );
	self setactionslot( 3, "weapon", item );
	self.botItem = item;
}

// the enemy the engine brain is fighting, or undefined
bot_enemy_player()
{
	num = self botenemynum();
	if ( num < 0 )
		return undefined;
	players = level.players;
	for ( i = 0; i < players.size; i++ )
	{
		if ( players[ i ] getentitynumber() == num )
			return players[ i ];
	}
	return undefined;
}

// back to the gun that has ammo
bot_back_to_gun()
{
	if ( isdefined( self.botPrimary ) && self getweaponammoclip( self.botPrimary ) + self getweaponammostock( self.botPrimary ) > 0 )
		self switchtoweapon( self.botPrimary );
	else if ( isdefined( self.botSidearm ) )
		self switchtoweapon( self.botSidearm );
}

// Brings the perk 1 weapon up when it suits the fight, puts the gun back when it does not. The engine brain fires
// whatever is in hand when it sees the enemy.
bot_item_think()
{
	self endon( "death" );
	self endon( "disconnect" );
	level endon( "game_ended" );
	self notify( "bot_item_think" );
	self endon( "bot_item_think" );

	item = self.botItem;
	if ( !isdefined( item ) || !isdefined( self.botPrimary ) )
		return;
	if ( item == "satchel_charge_mp" )
		self thread bot_satchel_watch();

	holdUntil = 0;
	for ( ;; )
	{
		wait 0.3;
		if ( isdefined( self.botUsingStreak ) )
			continue;

		cur = self getcurrentweapon();
		ammo = self getammocount( item );
		en = self bot_enemy_player();
		dist = 100000;
		if ( isdefined( en ) && self botenemyvisible() )
			dist = distance( self.origin, en.origin );

		want = false;
		if ( ammo > 0 )
		{
			if ( item == "m2_flamethrower_mp" )
				want = dist < 400 || ( cur == item && dist < 550 );
			else if ( item == "bazooka_mp" )
				want = ( dist > 600 && dist < 3000 ) || ( cur == item && dist > 400 && dist < 3500 );
			else if ( item == "satchel_charge_mp" )
				want = dist > 250 && dist < 800 && !isdefined( self.botSatchelOut );
		}

		if ( want && cur != item && ( cur == self.botPrimary || cur == self.botSidearm ) )
		{
			self switchtoweapon( item );
			holdUntil = gettime() + 1500;
			bot_log( "item", "t=" + gettime() + " " + self.name + " takes " + item + " dist=" + int( dist ) );
		}
		else if ( !want && cur == item && gettime() >= holdUntil )
		{
			self bot_back_to_gun();
			bot_log( "item", "t=" + gettime() + " " + self.name + " puts " + item + " away ammo=" + ammo );
		}
	}
}

// satchel charge: the engine brain throws it when it is in hand and an enemy is in sight; then the gun comes back and the
// charge is set off (the game's own alt_detonate) when an enemy comes near it, or after 20 seconds
bot_satchel_watch()
{
	self endon( "death" );
	self endon( "disconnect" );
	level endon( "game_ended" );

	for ( ;; )
	{
		self waittill( "grenade_fire", nade, weapname );
		if ( weapname != "satchel_charge_mp" || !isdefined( nade ) )
			continue;
		self.botSatchelOut = true;
		wait 0.6;
		self bot_back_to_gun();
		self thread bot_satchel_detonate( nade );
	}
}

bot_satchel_detonate( nade )
{
	self endon( "death" );
	self endon( "disconnect" );

	for ( t = 0; t < 80; t++ )
	{
		wait 0.25;
		if ( !isdefined( nade ) )
			break;
		if ( self getcurrentweapon() == "satchel_charge_mp" )
			continue;
		players = level.players;
		for ( i = 0; i < players.size; i++ )
		{
			p = players[ i ];
			if ( p == self || p.sessionstate != "playing" || !isalive( p ) )
				continue;
			if ( level.teamBased && p.pers[ "team" ] == self.pers[ "team" ] )
				continue;
			if ( distance( nade.origin, p.origin ) < 220 )
			{
				self notify( "alt_detonate" );
				bot_log( "item", "t=" + gettime() + " " + self.name + " sets off the satchel charge" );
				self.botSatchelOut = undefined;
				return;
			}
		}
	}
	if ( isdefined( nade ) )
		self notify( "alt_detonate" );
	self.botSatchelOut = undefined;
}

// Switch to the sidearm when a long gun is too clumsy: an enemy in sight within 200 units and a sniper rifle or machine gun
// in hand. (The empty-clip switch is bot_weapon_think.)
bot_secondary_think()
{
	self endon( "death" );
	self endon( "disconnect" );
	level endon( "game_ended" );
	self notify( "bot_secondary_think" );
	self endon( "bot_secondary_think" );

	if ( !isdefined( self.botPrimary ) || !isdefined( self.botSidearm ) )
		return;
	heavy = isdefined( self.pers[ "primaryWeapon" ] ) && bot_is_heavy( self.pers[ "primaryWeapon" ] );
	if ( !heavy )
		return;

	for ( ;; )
	{
		wait 0.3;
		if ( isdefined( self.botUsingStreak ) )
			continue;
		cur = self getcurrentweapon();
		en = self bot_enemy_player();
		dist = 100000;
		if ( isdefined( en ) && self botenemyvisible() )
			dist = distance( self.origin, en.origin );

		if ( cur == self.botPrimary && dist < 200 && self getweaponammoclip( self.botSidearm ) > 0 )
		{
			self switchtoweapon( self.botSidearm );
			bot_log( "switch", "t=" + gettime() + " " + self.name + " close fight, " + self.botPrimary + " -> " + self.botSidearm );
		}
		else if ( cur == self.botSidearm && dist > 350 && self getweaponammoclip( self.botPrimary ) > 0 )
			self switchtoweapon( self.botPrimary );
	}
}

bot_is_heavy( ref )
{
	heavy = "springfield type99rifle mosinrifle kar98k ptrs41 type99lmg dp28 mg42 30cal";
	t = strtok( heavy, " " );
	for ( i = 0; i < t.size; i++ )
	{
		if ( t[ i ] == ref )
			return true;
	}
	return false;
}

// ---- out of ammo ------------------------------------------------------------------------------------------------------
// Ghosts bots watch for "out_of_ammo" (every 0.5 s) and go for a dropped weapon. WaW has no proven way to list or pick up
// dropped items from script, so the stand-in is a resupply: when the primary and the sidearm are both dry (and no killstreak
// is being called in) the bot waits 6 s, as if it had walked to a weapon, and gets full ammo for both. One refill per life
// per 20 s.
bot_ammo_think()
{
	self endon( "death" );
	self endon( "disconnect" );
	level endon( "game_ended" );
	self notify( "bot_ammo_think" );
	self endon( "bot_ammo_think" );

	if ( !isdefined( self.botPrimary ) || !isdefined( self.botSidearm ) )
		return;

	for ( ;; )
	{
		wait 0.5;
		if ( getdvarint( "bot_personality" ) == 0 || isdefined( self.botUsingStreak ) )
			continue;
		if ( !bot_gun_dry( self.botPrimary ) || !bot_gun_dry( self.botSidearm ) )
			continue;

		bot_log( "ammo", "t=" + gettime() + " " + self.name + " out of ammo" );
		wait 6;
		if ( !bot_gun_dry( self.botPrimary ) || !bot_gun_dry( self.botSidearm ) )
			continue;
		self givemaxammo( self.botPrimary );
		self givemaxammo( self.botSidearm );
		self bot_back_to_gun();
		bot_log( "ammo", "t=" + gettime() + " " + self.name + " resupplied" );
		wait 20;
	}
}

bot_gun_dry( weapon )
{
	return self getweaponammoclip( weapon ) + self getweaponammostock( weapon ) <= 0;
}

// ---- personality ------------------------------------------------------------------------------------------------------
// Ghosts gives each bot a personality (default / run_and_gun / cqb / camper) and a think loop per personality. Here, per
// bot for the whole match: 40% default (engine roaming, nothing changed), 30% camper, 30% rusher. Both use the script goal
// the engine brain already follows when no enemy is in sight; with an enemy in sight the engine brain fights as before.
// bot_personality 0 turns it off. A help call (bot_find_attacker) clears the goal; the loop sets it again on the next tick.
bot_personality_kind()
{
	if ( isdefined( self.pers[ "botKind" ] ) )
		return self.pers[ "botKind" ];
	r = randomint( 100 );
	kind = "default";
	if ( r >= 70 )
		kind = "rusher";
	else if ( r >= 40 )
		kind = "camper";
	self.pers[ "botKind" ] = kind;
	return kind;
}

bot_personality_think()
{
	self endon( "death" );
	self endon( "disconnect" );
	level endon( "game_ended" );
	self notify( "bot_personality_think" );
	self endon( "bot_personality_think" );

	if ( bot_objective_mode() != "" )
		return;
	kind = self bot_personality_kind();
	if ( kind == "default" )
		return;

	wait randomintrange( 3, 6 );
	spot = undefined;
	rushGoal = undefined;
	until = 0;

	for ( ;; )
	{
		wait 1;
		if ( getdvarint( "bot_personality" ) == 0 || isdefined( self.botUsingStreak ) )
			continue;
		// a help call is walking this bot somewhere else
		if ( isdefined( self.help_time ) && gettime() - self.help_time < 2500 )
			continue;

		if ( kind == "camper" )
		{
			// hold one spot 15-25 s, then rest 5-10 s on the engine's own roaming, then pick another
			if ( !isdefined( spot ) || gettime() >= until )
			{
				if ( isdefined( spot ) )
				{
					spot = undefined;
					self botclearscriptgoal();
					wait randomintrange( 5, 11 );
					continue;
				}
				spot = bot_camp_spot();
				if ( !isdefined( spot ) )
					continue;
				until = gettime() + randomintrange( 15000, 25001 );
				bot_log( "personality", "t=" + gettime() + " " + self.name + " camps" );
			}
			self botsetscriptgoal( spot, 96 );
		}
		else
		{
			// rusher: head for where a living enemy is, new target every 4 s
			if ( gettime() < until )
				continue;
			targets = bot_streak_targets();
			if ( targets.size == 0 )
			{
				self botclearscriptgoal();
				rushGoal = undefined;
				continue;
			}
			t = targets[ randomint( targets.size ) ];
			// The native setter keeps the old path. Clear it before moving the goal.
			if ( !isdefined( rushGoal ) || distance( rushGoal, t.origin ) > 8 )
			{
				self botclearscriptgoal();
				rushGoal = t.origin;
			}
			self botsetscriptgoal( rushGoal, 200 );
			until = gettime() + 4000;
			bot_log( "personality", "t=" + gettime() + " " + self.name + " rushes " + t.name );
		}
	}
}

// a spawn point 400-1500 units away that this bot is not already at
bot_camp_spot()
{
	if ( !isdefined( level.spawnpoints ) || level.spawnpoints.size == 0 )
		return undefined;
	for ( i = 0; i < 12; i++ )
	{
		p = level.spawnpoints[ randomint( level.spawnpoints.size ) ];
		if ( !isdefined( p ) || !isdefined( p.origin ) )
			continue;
		d = distance( self.origin, p.origin );
		if ( d >= 400 && d <= 1500 )
			return p.origin;
	}
	return undefined;
}

// ---- objectives -------------------------------------------------------------------------------------------------------
// Ghosts has one objective script per mode (_bots_gametype_dom, _sd, ...). Here, for the WaW modes dom, koth (HQ), ctf, sd and
// sab: every 2 s each bot picks a place from the game's own objective objects and sets it as the script goal. The engine brain
// follows a script goal only while no enemy is in sight, so bots still fight whatever they meet. Capture-by-standing objects
// (Domination flags, HQ radio, CTF flag pickup and capture) complete by the bot reaching them. Objects that need the use
// button held (bomb plant and defuse, and any trigger the map makes a "use" trigger) need the engine brain to press it:
// this script only walks the bot there. Modes without an objective (tdm, war, dm) keep the personality loop.
// bot_personality 0 turns it off.
bot_objective_mode()
{
	gt = getdvar( "g_gametype" );
	if ( gt == "dom" || gt == "koth" || gt == "ctf" || gt == "sd" || gt == "sab" )
		return gt;
	return "";
}

bot_objective_think()
{
	self endon( "death" );
	self endon( "disconnect" );
	level endon( "game_ended" );
	self notify( "bot_objective_think" );
	self endon( "bot_objective_think" );

	mode = bot_objective_mode();
	if ( mode == "" )
		return;

	wait randomintrange( 4, 7 );
	for ( ;; )
	{
		wait 2;
		if ( getdvarint( "bot_personality" ) == 0 || isdefined( self.botUsingStreak ) )
			continue;
		// a help call is walking this bot somewhere else
		if ( isdefined( self.help_time ) && gettime() - self.help_time < 2500 )
			continue;
		if ( !isdefined( self.pers[ "team" ] ) || ( self.pers[ "team" ] != "axis" && self.pers[ "team" ] != "allies" ) )
			continue;

		self.botObjOrigin = undefined;
		self.botObjRadius = 64;
		self.botObjIndex = undefined;
		self.botObjUse = undefined;
		if ( mode == "dom" )
			self bot_obj_dom();
		else if ( mode == "koth" )
			self bot_obj_koth();
		else if ( mode == "ctf" )
			self bot_obj_ctf();
		else if ( mode == "sd" )
			self bot_obj_sd();
		else if ( mode == "sab" )
			self bot_obj_sab();

		// Bomb objectives request use by proximity. CTF checks the stock trigger type instead.
		if ( ( mode == "sd" || mode == "sab" ) && isdefined( self.botObjOrigin ) && self.botObjRadius <= 40 )
			self.botObjUse = true;

		if ( isdefined( self.botObjOrigin ) )
		{
			// the native brain keeps the old path when a new goal is set; a path that ends where the bot stands counts as "arrived"
			// and the bot never leaves. Drop the path first whenever the goal point changes.
			if ( !isdefined( self.botObjLast ) || distance( self.botObjLast, self.botObjOrigin ) > 8 )
				self botclearscriptgoal();
			self.botObjLast = self.botObjOrigin;
			self botsetscriptgoal( self.botObjOrigin, self.botObjRadius );
		}
		else
		{
			self.botObjLast = undefined;
			self botclearscriptgoal();
		}
	}
}

bot_obj_go( origin, radius )
{
	self.botObjOrigin = origin;
	self.botObjRadius = radius;
}

bot_other_team( team )
{
	if ( team == "axis" )
		return "allies";
	return "axis";
}

// The roles below (defender / escort / hunter, "me % 3") count along the bots of ONE team: entity numbers are spread over both
// teams unevenly, so using them directly gave one team almost only defenders and the other none. 0 = lowest entity number.
bot_team_rank()
{
	rank = 0;
	me = self getentitynumber();
	players = level.players;
	for ( i = 0; i < players.size; i++ )
	{
		p = players[ i ];
		if ( p == self || !isdefined( p.pers[ "isBot" ] ) )
			continue;
		if ( !isdefined( p.pers[ "team" ] ) || p.pers[ "team" ] != self.pers[ "team" ] )
			continue;
		if ( p getentitynumber() < me )
			rank++;
	}
	return rank;
}

// ---- Domination: every bot goes for a flag that is not the team's (spread over the flags). A bot only defends when an owned flag is
// being taken (an enemy is capturing it or standing within 350 units of it) and the bot is within 1200 units of it; at most 2 bots
// defend one flag. With nothing to capture and nothing to defend the bot gets no goal and roams as the engine brain does.
bot_dom_owner( flag )
{
	if ( !isdefined( flag.useObj ) )
		return "neutral";
	return flag.useObj maps\mp\gametypes\_gameobjects::getOwnerTeam();
}

bot_dom_crowd( index, team )
{
	n = 0;
	players = level.players;
	for ( i = 0; i < players.size; i++ )
	{
		p = players[ i ];
		if ( p == self || !isdefined( p.pers[ "isBot" ] ) || !isalive( p ) )
			continue;
		if ( !isdefined( p.pers[ "team" ] ) || p.pers[ "team" ] != team )
			continue;
		if ( isdefined( p.botObjIndex ) && p.botObjIndex == index )
			n++;
	}
	return n;
}

bot_dom_threat( flag, team )
{
	if ( isdefined( flag.useObj ) && isdefined( flag.useObj.claimTeam ) && flag.useObj.claimTeam != "none" && flag.useObj.claimTeam != team )
		return true;
	players = level.players;
	for ( i = 0; i < players.size; i++ )
	{
		p = players[ i ];
		if ( !isalive( p ) || p.sessionstate != "playing" )
			continue;
		if ( !isdefined( p.pers[ "team" ] ) || p.pers[ "team" ] == team )
			continue;
		if ( distance( p.origin, flag.origin ) < 350 )
			return true;
	}
	return false;
}

bot_obj_dom()
{
	flags = level.flags;
	if ( !isdefined( flags ) || flags.size == 0 )
		return;

	team = self.pers[ "team" ];
	best = -1;
	bestScore = 0;

	// defend: an owned flag that is being taken, close to this bot, with fewer than 2 of our bots on it. A bot defends one flag at
	// most 15 s, then attacks for at least 30 s, whatever the threat test says.
	canDefend = true;
	if ( isdefined( self.botDefendCool ) && gettime() < self.botDefendCool )
		canDefend = false;
	for ( i = 0; i < flags.size; i++ )
	{
		if ( !canDefend )
			break;
		if ( bot_dom_owner( flags[ i ] ) != team )
			continue;
		d = distance( self.origin, flags[ i ].origin );
		if ( d > 1200 || !bot_dom_threat( flags[ i ], team ) )
			continue;
		crowd = self bot_dom_crowd( i, team );
		if ( crowd >= 2 )
			continue;
		score = d + 700 * crowd;
		if ( best < 0 || score < bestScore )
		{
			best = i;
			bestScore = score;
		}
	}
	if ( best >= 0 )
	{
		if ( !isdefined( self.botDefendIdx ) || self.botDefendIdx != best )
		{
			self.botDefendIdx = best;
			self.botDefendStart = gettime();
		}
		else if ( gettime() - self.botDefendStart > 15000 )
		{
			self.botDefendCool = gettime() + 30000;
			self.botDefendIdx = undefined;
			best = -1;
		}
	}
	if ( best < 0 )
		self.botDefendIdx = undefined;

	if ( best >= 0 )
	{
		self.botObjIndex = best;
		self bot_obj_go( flags[ best ].origin, 12 );
		return;
	}

	// attack: the nearest flag that is not ours, spread over the flags
	for ( i = 0; i < flags.size; i++ )
	{
		if ( bot_dom_owner( flags[ i ] ) == team )
			continue;
		crowd = self bot_dom_crowd( i, team );
		score = distance( self.origin, flags[ i ].origin ) + 700 * crowd;
		if ( best < 0 || score < bestScore )
		{
			best = i;
			bestScore = score;
		}
	}
	if ( best < 0 )
		return;

	self.botObjIndex = best;
	self bot_obj_go( flags[ best ].origin, 12 );
}

// ---- HQ: everyone goes for the radio until the team owns it, then half of the team holds it
bot_obj_koth()
{
	radio = level.radio;
	if ( !isdefined( radio ) || !isdefined( radio.gameobject ) )
		return;

	pos = radio.origin;
	if ( isdefined( radio.trigorigin ) )
		pos = radio.trigorigin;

	owner = radio.gameobject maps\mp\gametypes\_gameobjects::getOwnerTeam();
	if ( owner == self.pers[ "team" ] )
	{
		if ( self bot_team_rank() % 2 == 0 )
			self bot_obj_go( pos, 150 );
		return;
	}
	self bot_obj_go( pos, 48 );
}

// ---- Capture the Flag: attack an available flag, recover ours when needed, and escort a friendly carrier.
bot_obj_ctf()
{
	if ( !isdefined( level.teamFlags ) || !isdefined( level.teamFlagZones ) )
		return;

	team = self.pers[ "team" ];
	enemy = bot_other_team( team );
	own = level.teamFlags[ team ];
	theirs = level.teamFlags[ enemy ];
	zone = level.teamFlagZones[ team ];
	if ( !isdefined( own ) || !isdefined( theirs ) || !isdefined( zone ) )
		return;

	carrier = theirs.carrier;
	if ( isdefined( carrier ) && carrier == self )
	{
		self bot_ctf_score( zone );
		return;
	}
	recoverer = undefined;
	if ( isdefined( own.carrier ) )
	{
		recoverer = self bot_ctf_closest( own.carrier.origin, carrier, undefined );
		if ( isdefined( recoverer ) && recoverer == self )
		{
			self bot_obj_go( own.carrier.origin, 64 );
			return;
		}
	}
	else if ( level.touchReturn && ( own maps\mp\gametypes\_gameobjects::isObjectAwayFromHome() ) )
	{
		recoverer = self bot_ctf_closest( own.trigger.origin, carrier, undefined );
		if ( isdefined( recoverer ) && recoverer == self )
		{
			self bot_ctf_touch( own );
			return;
		}
	}

	if ( !isdefined( carrier ) )
	{
		self bot_ctf_touch( theirs );
		return;
	}

	// The flag is already on its way home. Send an escort and let the rest move freely.
	escort = self bot_ctf_closest( carrier.origin, carrier, recoverer );
	if ( isdefined( escort ) && escort == self )
		self bot_obj_go( carrier.origin, 160 );
}

bot_ctf_touch( object )
{
	// A path can finish outside the stock pickup/capture trigger with a broad goal radius.
	self bot_obj_go( object.trigger.origin, 12 );
	if ( object.triggerType == "use" )
		self.botObjUse = true;
}

bot_ctf_score( zone )
{
	self bot_ctf_touch( zone );
	if ( !isdefined( zone.botScoreOrigin ) )
	{
		// A brush trigger's origin can sit below the walking surface.
		origin = zone.trigger.origin;
		ground = bulletTrace( origin + ( 0, 0, 96 ), origin - ( 0, 0, 16 ), false, undefined );
		zone.botScoreOrigin = origin;
		if ( ground[ "fraction" ] > 0 && ground[ "fraction" ] < 1 && ground[ "normal" ][ 2 ] > 0.7 )
			zone.botScoreOrigin = ground[ "position" ];
	}
	self.botObjOrigin = zone.botScoreOrigin;
}

bot_ctf_closest( origin, carrier, recoverer )
{
	closest = undefined;
	closestDistance = 0;
	closestNumber = 0;
	players = level.players;
	for ( i = 0; i < players.size; i++ )
	{
		p = players[ i ];
		if ( ( isdefined( carrier ) && p == carrier ) || ( isdefined( recoverer ) && p == recoverer ) )
			continue;
		if ( !isdefined( p.pers[ "isBot" ] ) || !isalive( p ) || p.sessionstate != "playing" || isdefined( p.botUsingStreak ) )
			continue;
		if ( !isdefined( p.pers[ "team" ] ) || p.pers[ "team" ] != self.pers[ "team" ] )
			continue;
		if ( isdefined( p.help_time ) && gettime() - p.help_time < 2500 )
			continue;
		d = distancesquared( p.origin, origin );
		number = p getentitynumber();
		if ( !isdefined( closest ) || d < closestDistance || ( d == closestDistance && number < closestNumber ) )
		{
			closest = p;
			closestDistance = d;
			closestNumber = number;
		}
	}
	return closest;
}

// ---- Search and Destroy: the bomb carrier walks to one site, half of the others pick up a dropped bomb, the rest escort or
// wait at the site; defenders spread over the sites; after the plant attackers guard it and defenders go to defuse
bot_obj_sd()
{
	if ( !isdefined( level.bombZones ) || level.bombZones.size == 0 )
		return;

	team = self.pers[ "team" ];
	attackers = ( team == game[ "attackers" ] );
	me = self bot_team_rank();

	if ( level.bombPlanted && isdefined( level.sdBombModel ) )
	{
		if ( attackers )
			self bot_obj_go( level.sdBombModel.origin, 350 );
		else
			self bot_obj_go( level.sdBombModel.origin, 40 );
		return;
	}

	if ( !attackers )
	{
		site = level.bombZones[ me % level.bombZones.size ];
		self bot_obj_go( site.curOrigin, 300 );
		return;
	}

	if ( !isdefined( level.botSiteIndex ) )
		level.botSiteIndex = randomint( level.bombZones.size );
	site = level.bombZones[ level.botSiteIndex ];

	bomb = level.sdBomb;
	if ( isdefined( bomb ) && isdefined( bomb.carrier ) )
	{
		if ( bomb.carrier == self )
			self bot_obj_go( site.curOrigin, 40 );
		else
			self bot_obj_go( bomb.carrier.origin, 250 );
		return;
	}
	if ( isdefined( bomb ) && me % 2 == 0 )
	{
		self bot_obj_go( bomb.curOrigin, 40 );
		return;
	}
	self bot_obj_go( site.curOrigin, 350 );
}

// ---- Sabotage: the bomb carrier walks to the enemy site, teammates escort, enemies hunt the carrier, half of the team fetches a
// dropped bomb while the rest guards the own site; after a plant the planting team guards the site and the other team defuses
bot_obj_sab()
{
	if ( !isdefined( level.bombZones ) )
		return;

	team = self.pers[ "team" ];
	mine = level.bombZones[ team ];
	theirs = level.bombZones[ bot_other_team( team ) ];
	if ( !isdefined( mine ) || !isdefined( theirs ) )
		return;

	me = self bot_team_rank();
	if ( level.bombPlanted )
	{
		if ( isdefined( level.bombPlantedBy ) && level.bombPlantedBy == team )
			self bot_obj_go( theirs.curOrigin, 300 );
		else
			self bot_obj_go( mine.curOrigin, 40 );
		return;
	}

	bomb = level.sabBomb;
	if ( !isdefined( bomb ) )
		return;
	if ( isdefined( bomb.carrier ) )
	{
		if ( bomb.carrier == self )
			self bot_obj_go( theirs.curOrigin, 40 );
		else if ( isdefined( bomb.carrier.pers[ "team" ] ) && bomb.carrier.pers[ "team" ] == team )
			self bot_obj_go( bomb.carrier.origin, 250 );
		else
			self bot_obj_go( bomb.carrier.origin, 150 );
		return;
	}
	if ( me % 2 == 0 )
		self bot_obj_go( bomb.curOrigin, 40 );
	else
		self bot_obj_go( mine.curOrigin, 300 );
}

// Holds the use button (engine botAction "+use") while the bot stands at a "be exactly there" objective: bomb plant, defuse, bomb
// or flag pickup. The game's own use-hold code (_gameobjects useHoldThink) does the rest: it gives the bomb weapon, runs the
// bar and plants or defuses. Needs the native bot file that passes the use button through (the brain used to clear it).
// The button is released as soon as the bot leaves, and on every spawn (a bot that died holding it would keep it).
bot_use_think()
{
	self endon( "death" );
	self endon( "disconnect" );
	level endon( "game_ended" );
	self notify( "bot_use_think" );
	self endon( "bot_use_think" );

	self botaction( "-use" );
	held = false;
	for ( ;; )
	{
		wait 0.25;
		want = false;
		if ( getdvarint( "bot_personality" ) != 0 && isdefined( self.botObjUse ) && isdefined( self.botObjOrigin ) )
		{
			if ( distance( self.origin, self.botObjOrigin ) < 70 )
				want = true;
		}
		if ( want && !held )
		{
			self botaction( "+use" );
			held = true;
			bot_log( "use", "t=" + gettime() + " " + self.name + " holds use" );
		}
		else if ( !want && held )
		{
			self botaction( "-use" );
			held = false;
		}
	}
}

// Black Ops engine weapon choice (0x82365568): when the gun in hand has an empty clip and the other one does not,
// take the other one.
bot_weapon_think()
{
	self endon( "death" );
	self endon( "disconnect" );
	self notify( "bot_weapon_think" );
	self endon( "bot_weapon_think" );

	if ( !isdefined( self.botPrimary ) )
		return;

	for ( ;; )
	{
		wait 0.05;
		// leave the hands alone while a killstreak is being called in
		if ( isdefined( self.botUsingStreak ) )
			continue;
		current = self getcurrentweapon();
		if ( current == self.botPrimary )
			other = self.botSidearm;
		else if ( current == self.botSidearm )
			other = self.botPrimary;
		else
			continue;
		if ( self getweaponammoclip( current ) > 0 || self getweaponammoclip( other ) <= 0 )
			continue;
		self switchtoweapon( other );
		bot_log( "switch", "t=" + gettime() + " " + self.name + " " + current + " empty -> " + other );
		wait 1.5;
	}
}

// Black Ops order: loadout first, then the owned killstreak is handed back (killstreakWaiter -> giveOwnedKillstreak).
bot_streak_handback()
{
	self endon( "death" );
	self endon( "disconnect" );
	wait 0.5;
	self bot_streak_give_back( "spawn" );
}

bot_streak_give_back( why )
{
	item = self.pers[ "hardPointItem" ];
	if ( !isdefined( item ) || item == "" || self hasweapon( item ) )
		return;
	self maps\mp\gametypes\_hardpoints::giveOwnedHardpointItem();
}

// ---- killstreaks ------------------------------------------------------------------------------------------------------
// Black Ops bot_killstreak_think: every 3-4 seconds, call in the killstreak the bot owns. WaW has recon plane
// (radar_mp), artillery (artillery_mp) and dogs (dogs_mp). The game's own hardpointItemWaiter does the rest when the
// weapon comes up, the same as for a human.
bot_killstreak_think()
{
	self endon( "death" );
	self endon( "disconnect" );
	level endon( "game_ended" );
	self notify( "bot_killstreak_think" );
	self endon( "bot_killstreak_think" );

	self.botUsingStreak = undefined;
	wait 1;

	for ( ;; )
	{
		wait randomintrange( 3, 5 );
		if ( isdefined( self.botObjUse ) || ( isdefined( self.isFlagCarrier ) && self.isFlagCarrier ) )
			continue;

		weapon = self.pers[ "hardPointItem" ];
		if ( !isdefined( weapon ) )
			continue;
		if ( !self hasweapon( weapon ) )
		{
			self bot_streak_give_back( "loop" );
			continue;
		}
		// PORT: don't pull it out when the game would refuse it
		if ( weapon == "artillery_mp" && ( isdefined( level.artilleryInProgress ) || bot_streak_targets().size == 0 ) )
			continue;
		if ( weapon == "dogs_mp" && isdefined( level.dogs ) )
			continue;

		last = self getcurrentweapon();
		if ( last == weapon || last == "none" )
			last = self.botPrimary;

		self.botUsingStreak = true;
		if ( weapon == "artillery_mp" )
			self bot_killstreak_location( weapon );
		else
			self bot_killstreak_use( weapon );

		// back to the gun if the game has not already done it
		wait 0.05;
		current = self getcurrentweapon();
		if ( ( current == weapon || current == "none" ) && isdefined( last ) )
			self switchtoweapon( last );
		if ( weapon == "dogs_mp" && !isdefined( self.pers[ "hardPointItem" ] ) )
			level.dogsOwner = self;
		self.botUsingStreak = undefined;
		bot_log( "streak", "t=" + gettime() + " " + self.name + " " + weapon + " used=" + !isdefined( self.pers[ "hardPointItem" ] ) );
	}
}

// bring the killstreak up and wait for it to be in hand (PORT: give up after 3 s instead of waiting for ever)
bot_killstreak_use( weapon )
{
	self thread bot_streak_watch();
	self thread bot_streak_timeout();
	self switchtoweapon( weapon );
	self waittill( "bot_streak_ready" );
}

bot_streak_watch()
{
	self endon( "death" );
	self endon( "disconnect" );
	self endon( "bot_streak_ready" );
	self waittill( "weapon_change" );
	self notify( "bot_streak_ready" );
}

bot_streak_timeout()
{
	self endon( "death" );
	self endon( "disconnect" );
	self endon( "bot_streak_ready" );
	wait 3;
	self notify( "bot_streak_ready" );
}

// living players artillery can be aimed at
bot_streak_targets()
{
	targets = [];
	players = level.players;
	for ( i = 0; i < players.size; i++ )
	{
		player = players[ i ];
		if ( player == self || player.sessionstate != "playing" )
			continue;
		if ( level.teamBased && player.pers[ "team" ] == self.pers[ "team" ] )
			continue;
		targets[ targets.size ] = player;
	}
	return targets;
}

// Black Ops bot_killstreak_location: open the map, wait 2 s, pick a spot within 512 units of a random enemy
bot_killstreak_location( weapon )
{
	self bot_killstreak_use( weapon );
	self freezecontrols( true );

	for ( i = 0; i < 20; i++ )
	{
		if ( isdefined( self.selectingLocation ) )
			break;
		wait 0.05;
	}
	if ( !isdefined( self.selectingLocation ) )
	{
		self freezecontrols( false );
		return;
	}

	wait 2;

	targets = bot_streak_targets();
	if ( targets.size > 0 )
	{
		target = targets[ randomint( targets.size ) ];
		origin = target.origin + ( randomintrange( -512, 512 ), randomintrange( -512, 512 ), 0 );
		wait 0.25;
		self notify( "confirm_location", origin );

		// PORT safety: the game takes the artillery away on use; if the strike started and it is still here, take it
		wait 0.5;
		if ( isdefined( level.artilleryInProgress ) && isdefined( self.pers[ "hardPointItem" ] ) && self.pers[ "hardPointItem" ] == weapon )
		{
			self takeweapon( weapon );
			self setactionslot( 4, "" );
			self.pers[ "hardPointItem" ] = undefined;
		}
	}
	else
		self notify( "cancel_location" );

	self freezecontrols( false );
}

// ---- dogs ------------------------------------------------------------------------------------------------------------
// Black Ops bot_dogs_think: once a second, an enemy dog within 1024 units becomes the bot's enemy (engine SetScriptEnemy,
// here botSetScriptEnemy). PORT: Black Ops waits for level notify "called_in_the_dogs"; WaW has no such notify, so poll.
// WaW dogs keep their owner in the engine only, so the bot that called them in is remembered in level.dogsOwner.
bot_dogs_think()
{
	self endon( "death" );
	self endon( "disconnect" );
	self notify( "bot_dogs_think" );
	self endon( "bot_dogs_think" );

	myteam = self.pers[ "team" ];

	for ( ;; )
	{
		wait 1;
		if ( !isdefined( level.dogs ) )
		{
			level.dogsOwner = undefined;
			continue;
		}
		if ( level.dogs.size <= 0 )
			continue;

		for ( i = 0; i < level.dogs.size; i++ )
		{
			dog = level.dogs[ i ];
			if ( !isdefined( dog ) )
				continue;
			if ( !isalive( dog ) )
				continue;
			if ( level.teamBased && isdefined( dog.aiteam ) && dog.aiteam == myteam )
				continue;
			if ( isdefined( level.dogsOwner ) && level.dogsOwner == self )
				continue;
			if ( distancesquared( self.origin, dog.origin ) < 1024 * 1024 )
			{
				self botsetscriptenemy( dog );
				break;
			}
		}
	}
}

// ---- log (botlog.txt in the mod folder, one file per match, capped per kind) ----------------------------------------
bot_log( kind, text )
{
	// off unless bot_log is 1: every line is a file write on the game thread and stalls the match for up to 0.65 s
	if ( getdvarint( "bot_log" ) != 1 )
		return;

	if ( !isdefined( game[ "botlog" ] ) )
	{
		game[ "botlog" ] = [];
		f = fs_fopen( "botlog.txt", "write" );
		if ( f <= 0 )
			return;
		fs_writeline( f, "bot log: " + getdvar( "mapname" ) + " " + getdvar( "g_gametype" ) );
		fs_fclose( f );
	}
	if ( !isdefined( game[ "botlog" ][ kind ] ) )
		game[ "botlog" ][ kind ] = 0;
	if ( game[ "botlog" ][ kind ] >= 40 )
		return;
	game[ "botlog" ][ kind ]++;

	f = fs_fopen( "botlog.txt", "append" );
	if ( f <= 0 )
		return;
	fs_writeline( f, kind + " " + text );
	fs_fclose( f );
}

// degrees between where the bot faces and the direction to the other player
bot_off_angle( other )
{
	want = vectortoangles( other.origin - self.origin );
	have = self getplayerangles();
	d = want[ 1 ] - have[ 1 ];
	while ( d > 180 )
		d -= 360;
	while ( d < -180 )
		d += 360;
	if ( d < 0 )
		d *= -1;
	return int( d );
}

// did the bot turn after being hit? facing and target before, and again 1.5 seconds later
bot_log_shot( attacker )
{
	self endon( "disconnect" );

	if ( isdefined( self.botShotLog ) && gettime() - self.botShotLog < 3000 )
		return;
	self.botShotLog = gettime();

	who = attacker getentitynumber();
	line = "t=" + gettime() + " " + self.name + " hit by #" + who + " | before: off=" + self bot_off_angle( attacker ) + " enemy=#" + self botenemynum() + " seen=" + self botenemyvisible();

	// let the damage land first: a killed bot cannot turn
	wait 1.5;
	if ( !isalive( self ) || !isdefined( attacker ) )
		line = line + " | after: died or attacker gone";
	else
		line = line + " | after: off=" + self bot_off_angle( attacker ) + " enemy=#" + self botenemynum() + " seen=" + self botenemyvisible();
	bot_log( "shot", line );
}

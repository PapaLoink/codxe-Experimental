#include maps\mp\gametypes\_hud_util;

init()
{
	precacheShader( "xpbar" );
	precacheShader( "hud_xpticker480" );
	precacheShader( "hud_xpticker480ws" );
	level thread onConnect();
	level thread saveAtEnd();
}

onConnect()
{
	for ( ;; )
	{
		level waittill( "connected", player );

		if ( player isbot() )
			continue;

		player thread classStats();
		player thread hudDvars();
		player thread saveOnLeaveNow();
		player thread xpStats();
		player thread progressCheck();
		player thread lockText();
	}
}

xpShader( x, y, w, h, col, a, srt )
{
	e = newClientHudElem( self );
	e.horzAlign = "fullscreen";
	e.vertAlign = "fullscreen";
	e.alignX = "left";
	e.alignY = "top";
	e.x = x;
	e.y = y;
	e.sort = srt;
	e.alpha = a;
	e.color = col;
	e.foreground = true;
	e.archived = false;
	e.hidewheninmenu = true;
	e setShader( "white", w, h );
	return e;
}

xpBar()
{
	self endon( "disconnect" );

	wait 2;

	tick = "hud_xpticker480";

	if ( getDvarInt( "wideScreen" ) )
		tick = "hud_xpticker480ws";

	fill = self xpShader( 0, 462, 1, 14, ( 1, 1, 1 ), 1, 1 );
	fill setShader( "xpbar", 1, 14 );

	strip = self xpShader( 0, 458, 640, 22, ( 1, 1, 1 ), 1, 3 );
	strip setShader( tick, 640, 22 );

	last = -1;

	for ( ;; )
	{
		wait 0.5;

		if ( !isdefined( self.pers[ "rank" ] ) || !isdefined( self.pers[ "rankxp" ] ) )
			continue;

		xp = self.pers[ "rankxp" ];
		rank = self.pers[ "rank" ];

		if ( xp == last )
			continue;

		last = xp;

		minxp = maps\mp\gametypes\_rank::getRankInfoMinXP( rank );
		maxxp = maps\mp\gametypes\_rank::getRankInfoMaxXp( rank );

		frac = 0;

		if ( maxxp > minxp )
			frac = ( xp - minxp ) / ( maxxp - minxp );

		if ( frac < 0 )
			frac = 0;

		if ( frac > 1 )
			frac = 1;

		w = int( 640 * frac );

		if ( w < 1 )
			w = 1;

		fill setShader( "xpbar", w, 14 );
	}
}

xpSaver()
{
	self endon( "disconnect" );

	last = -1;

	for ( ;; )
	{
		wait 3;

		if ( !isdefined( self.pers[ "rankxp" ] ) )
			continue;

		if ( self.pers[ "rankxp" ] != last )
		{
			last = self.pers[ "rankxp" ];
			cmdexec( "updategamerprofile" );
		}
	}
}

flushAtEnd()
{
	level waittill( "game_ended" );
	wait 1;
	cmdexec( "updategamerprofile" );

	// the match bonus XP and level-up come later (give_match_bonus); stock writes them to the stats in memory, flush them to the profile too
	level waittill( "give_match_bonus" );
	wait 1.5;
	cmdexec( "updategamerprofile" );
}


classSetup()
{
	self endon( "disconnect" );

	wait 8;

	cacLvl = featLevel( "feature_cac", 4 );
	chalLvl = featLevel( "feature_challenges", 4 );

	for ( ;; )
	{
		if ( isdefined( self.pers[ "rank" ] ) )
		{
			lvl = self.pers[ "rank" ] + 1;
			changed = false;

			if ( lvl < cacLvl )
			{
				if ( self getStat( 260 ) > 0 )
				{
					self setStat( 260, 0 );
					changed = true;
				}
			}
			else
			{
				if ( self getStat( 260 ) <= 0 )
				{
					self setStat( 260, 2 );
					changed = true;
				}

				if ( self getStat( 201 ) == 0 )
					self fillClasses();
			}

			if ( lvl < chalLvl )
			{
				if ( self getStat( 263 ) > 0 )
				{
					self setStat( 263, 0 );
					changed = true;
				}
			}
			else
			{
				if ( self getStat( 263 ) <= 0 )
				{
					self setStat( 263, 2 );
					changed = true;
				}
			}

			if ( changed )
				cmdexec( "updategamerprofile" );
		}

		wait 10;
	}
}

featLevel( feat, def )
{
	for ( i = 0; i < 70; i++ )
	{
		f = tableLookup( "mp/ranktable.csv", 0, i, 15 );

		if ( isdefined( f ) && f != "" && isSubStr( f, feat ) )
			return i + 1;
	}

	return def;
}

fillClasses()
{
	for ( k = 0; k < 5; k++ )
	{
		b = 200 + k * 10;

		self setStat( b + 0, clsWeapon( clsRef( b + 0 ) ) );

		pw = clsRef( b + 1 );
		self setStat( b + 1, clsWeapon( pw ) );
		self setStat( b + 2, clsAttach( pw, clsRef( b + 2 ) ) );

		sw = clsRef( b + 3 );
		self setStat( b + 3, clsWeapon( sw ) );
		self setStat( b + 4, clsAttach( sw, clsRef( b + 4 ) ) );

		self setStat( b + 5, clsPerk( clsRef( b + 5 ) ) );
		self setStat( b + 6, clsPerk( clsRef( b + 6 ) ) );
		self setStat( b + 7, clsPerk( clsRef( b + 7 ) ) );
		self setStat( b + 8, clsWeapon( clsRef( b + 8 ) ) );
		self setStat( b + 9, int( clsRef( b + 9 ) ) );
		self setStat( b + 105, clsPerk( clsRef( b + 105 ) ) );
	}

	cmdexec( "updategamerprofile" );
}

clsRef( n )
{
	return tableLookup( "mp/classTable.csv", 1, n, 4 );
}

clsWeapon( ref )
{
	if ( !isdefined( ref ) || ref == "" || ref == "none" )
		return 0;

	v = tableLookup( "mp/statsTable.csv", 4, ref, 0 );

	if ( !isdefined( v ) || v == "" )
		return 0;

	return int( v );
}

clsPerk( ref )
{
	if ( !isdefined( ref ) || ref == "" || ref == "none" )
		return 0;

	v = tableLookup( "mp/statsTable.csv", 6, ref, 0 );

	if ( !isdefined( v ) || v == "" )
		return 0;

	return int( v );
}

clsAttach( w, a )
{
	if ( !isdefined( a ) || a == "" || a == "none" )
		return 0;

	for ( k = 1; k < 8; k++ )
	{
		v = tableLookup( "mp/statsTable.csv", 4, w, 11 + k );

		if ( isdefined( v ) && v == a )
			return k;
	}

	return 0;
}


lockText()
{
	self endon( "disconnect" );

	wait 3;

	cac = featLevel( "feature_cac", 4 );
	chal = featLevel( "feature_challenges", 4 );
	pres = 55;

	if ( isdefined( level.maxRank ) )
		pres = level.maxRank + 1;

	self setClientDvar( "ui_lk_a", "set ui_hint_text Unlocked at Level " + cac );
	self setClientDvar( "ui_lk_c", "set ui_hint_text Unlocked at Level " + chal );
	self setClientDvar( "ui_lk_p", "set ui_hint_text Unlocked at Level " + pres );
}


progressCheck()
{
	self endon( "disconnect" );

	wait 6;

	if ( !level.rankedMatch )
	{
		level.rankedMatch = true;
		level.onlineGame = true;
	}

	if ( !isdefined( level.xpScale ) || level.xpScale < 1 )
		level.xpScale = 1;

	if ( !isdefined( self.pers[ "rankxp" ] ) )
		self.pers[ "rankxp" ] = self getStat( 2301 );

	if ( !isdefined( self.pers[ "rank" ] ) )
		self.pers[ "rank" ] = self maps\mp\gametypes\_rank::getRankForXp( self.pers[ "rankxp" ] );

	if ( isSubStr( toLower( self.name ), "abadavatar" ) )
		self iprintlnbold( "^1Signed in as the exploit profile. Sign in with your own profile or your progress is saved to the wrong account." );

	self iprintln( "^2Progression on for " + self.name + ": Level " + ( self.pers[ "rank" ] + 1 ) + "  XP " + self.pers[ "rankxp" ] );
}


saveOnLeave()
{
	self waittill( "disconnect" );

	cmdexec( "updategamerprofile" );
}


flushAtExit()
{
	level waittill( "exitLevel_called" );

	cmdexec( "updategamerprofile" );
}

hudDvars()
{
	self endon( "disconnect" );

	self setClientDvar( "ui_hud_showstanceicon", "1" );

	for ( ;; )
	{
		self waittill( "spawned_player" );
		self setClientDvar( "ui_hud_showstanceicon", "1" );
	}
}

xpFileName()
{
	n = toLower( self.name );
	out = "";

	for ( i = 0; i < n.size; i++ )
	{
		c = n[ i ];

		if ( isSubStr( "abcdefghijklmnopqrstuvwxyz0123456789", c ) )
			out += c;
		else
			out += "_";
	}

	return "scriptdata/xp_" + out + ".txt";
}

pv( key )
{
	if ( isdefined( self.pers[ key ] ) )
		return self.pers[ key ];

	return 0;
}

loadXP()
{
	// stock source first: the engine stats (restored from the profile's mpdata at sign-in). The older sources below only fill
	// what the stats cannot (time played) and stand in when the stats are empty (new profile, other players, stats not loaded yet).
	self loadXPLegacy();

	// every one of these only grows, and the engine copy of the counters can lag the file (seen: stats 4790/457 vs file 5542/531),
	// so take the larger value, never the smaller
	ids = [];
	ids[ 0 ] = 2301;
	ids[ 1 ] = 2302;
	ids[ 2 ] = 2303;
	ids[ 3 ] = 2305;
	ids[ 4 ] = 2308;
	ids[ 5 ] = 2307;
	ids[ 6 ] = 2304;

	changed = false;

	for ( i = 0; i < 7; i++ )
	{
		v = self getStat( ids[ i ] );

		if ( v > self.sv[ i ] )
		{
			self.sv[ i ] = v;
			changed = true;
		}
	}

	if ( changed )
		self applyLoadedXP();
}

loadXPLegacy()
{
	self.sv = [];

	for ( i = 0; i < 8; i++ )
		self.sv[ i ] = 0;

	// host: the native side already read the XP file when the profile signed in (ui_xpload = 8 numbers), no file access here
	if ( self getEntityNumber() == 0 )
	{
		// a save of this profile that the native side has not written yet (ui_xpsave) is newer than the file (ui_xpload)
		ns = strTok( getDvar( "ui_xpsave" ), " " );
		if ( ns.size == 14 && ns[ 13 ] == self profKey() )
		{
			idx = [];
			idx[ 0 ] = 0;
			idx[ 1 ] = 2;
			idx[ 2 ] = 3;
			idx[ 3 ] = 4;
			idx[ 4 ] = 5;
			idx[ 5 ] = 6;
			idx[ 6 ] = 7;
			idx[ 7 ] = 8;

			for ( i = 0; i < 8; i++ )
				self.sv[ i ] = int( ns[ idx[ i ] ] );

			self applyLoadedXP();
			return;
		}

		nv = strTok( getDvar( "ui_xpload" ), " " );

		if ( nv.size == 8 )
		{
			for ( i = 0; i < 8; i++ )
				self.sv[ i ] = int( nv[ i ] );

			self applyLoadedXP();
			return;
		}
	}

	path = self xpFileName();

	if ( !fs_testfile( path ) )
		return;

	f = fs_fopen( path, "read" );

	if ( f <= 0 )
		return;

	for ( i = 0; i < 8; i++ )
	{
		line = fs_readline( f );

		if ( !isdefined( line ) )
			break;

		self.sv[ i ] = int( line );
	}

	fs_fclose( f );

	self applyLoadedXP();
}

applyLoadedXP()
{
	if ( self.sv[ 0 ] > 0 )
	{
		self.pers[ "rankxp" ] = self.sv[ 0 ];
		self.pers[ "rank" ] = self maps\mp\gametypes\_rank::getRankForXp( self.sv[ 0 ] );
	}
}

syncStats( xp, sc, ki, de, hs, asst, st )
{
	r = self maps\mp\gametypes\_rank::getRankForXp( xp );
	mn = maps\mp\gametypes\_rank::getRankInfoMinXP( r );
	mx = maps\mp\gametypes\_rank::getRankInfoMaxXP( r );
	lvl = r + 1;
	cac = featLevel( "feature_cac", 4 );
	chal = featLevel( "feature_challenges", 4 );
	level.t_sync = getTime();
	cmdexec( "statSet 252 " + r );
	cmdexec( "statSet 2301 " + xp );
	cmdexec( "statSet 2351 " + mn );
	cmdexec( "statSet 2352 " + mx );
	cmdexec( "statSet 2302 " + sc );
	cmdexec( "statSet 2303 " + ki );
	cmdexec( "statSet 2305 " + de );
	cmdexec( "statSet 2307 " + asst );
	cmdexec( "statSet 2308 " + hs );
	cmdexec( "statSet 2304 " + st );

	// 260 create-a-class, 263 challenges: 0 locked, 1 seen, 2 NEW. The menus write 1 when opened and the
	// profile saver keeps it, so NEW (2) is only written over a stat that was never set.
	if ( lvl < cac )
		cmdexec( "statSet 260 0" );
	else if ( self getStat( 260 ) <= 0 )
		cmdexec( "statSet 260 2" );

	if ( lvl < chal )
		cmdexec( "statSet 263 0" );
	else if ( self getStat( 263 ) <= 0 )
		cmdexec( "statSet 263 2" );
}

saveProfile()
{
	xp = self pv( "rankxp" );
	sc = self.sv[ 1 ] + self pv( "score" );
	ki = self.sv[ 2 ] + self pv( "kills" );
	de = self.sv[ 3 ] + self pv( "deaths" );
	hs = self.sv[ 4 ] + self pv( "headshots" );
	asst = self.sv[ 5 ] + self pv( "assists" );
	st = self pv( "best_kill_streak" );

	if ( self.sv[ 6 ] > st )
		st = self.sv[ 6 ];

	tp = self.sv[ 7 ];

	if ( isdefined( self.t0 ) )
		tp += int( ( getTime() - self.t0 ) / 1000 );

	sig = xp + "," + sc + "," + ki + "," + de + "," + hs + "," + asst + "," + st;

	if ( isdefined( self.lastsig ) && self.lastsig == sig )
		return;

	self.lastsig = sig;
	level.t_save = getTime();

	self syncStats( xp, sc, ki, de, hs, asst, st );

	if ( self getEntityNumber() == 0 )
	{
		// host: no file access during the match. The native side (nat_core XpTick) writes the XP file, the menu panel files
		// and runs ui_xp.cfg while the menus are idle. Text: xp rank score kills deaths headshots assists streak time cac lk_a lk_c lk_p key
		r = self maps\mp\gametypes\_rank::getRankForXp( xp );
		la = featLevel( "feature_cac", 4 );
		lc = featLevel( "feature_challenges", 4 );
		cac = 0;

		if ( r + 1 >= la )
			cac = 2;

		setDvar( "ui_xpsave", xp + " " + r + " " + sc + " " + ki + " " + de + " " + hs + " " + asst + " " + st + " " + tp + " " + cac + " " + la + " " + lc + " " + prestigeLevel() + " " + self profKey() );
	}
	else
	{
		self saveXPFile( xp, sc, ki, de, hs, asst, st, tp );
	}

	// the shared panel file is for the profile signed in on THIS console (the host), never for a remote player
	if ( self getEntityNumber() != 0 )
	{
		self uiCfg( "profiles/" + self profKey() + "_ui.cfg", xp, sc, ki, de, hs, asst, st, tp );
	}

	// the unlock list (.grants) only changes with the level. Rebuilding it costs about 700 table lookups and 400 file lines
	// on the game thread, so it is only rebuilt when the level changed during this match or the file is missing.
	if ( self grantsStale() )
		self saveStatsCfg();
}

saveXPFile( xp, sc, ki, de, hs, asst, st, tp )
{
	f = fs_fopen( self xpFileName(), "write" );

	if ( f > 0 )
	{
		fs_writeline( f, "" + xp );
		fs_writeline( f, "" + sc );
		fs_writeline( f, "" + ki );
		fs_writeline( f, "" + de );
		fs_writeline( f, "" + hs );
		fs_writeline( f, "" + asst );
		fs_writeline( f, "" + st );
		fs_writeline( f, "" + tp );
		fs_fclose( f );
	}
}

grantsStale()
{
	if ( !fs_testfile( "profiles/" + self profKey() + ".grants" ) )
		return true;

	if ( !isdefined( self.sv ) || self.sv[ 0 ] <= 0 )
		return true;

	return self maps\mp\gametypes\_rank::getRankForXp( self.sv[ 0 ] ) != self maps\mp\gametypes\_rank::getRankForXp( self pv( "rankxp" ) );
}

uiCfg( path, xp, sc, ki, de, hs, asst, st, tp )
{
	g = fs_fopen( path, "write" );

	if ( g > 0 )
	{
		fs_writeline( g, "set ui_sxp " + xp );
		fs_writeline( g, "set ui_srk " + self maps\mp\gametypes\_rank::getRankForXp( xp ) );
		fs_writeline( g, "set ui_stat_rankxp " + xp );
		fs_writeline( g, "set ui_stat_score " + sc );
		fs_writeline( g, "set ui_stat_kills " + ki );
		fs_writeline( g, "set ui_stat_deaths " + de );
		fs_writeline( g, "set ui_stat_headshots " + hs );
		fs_writeline( g, "set ui_stat_assists " + asst );
		fs_writeline( g, "set ui_stat_kill_streak " + st );
		fs_writeline( g, "set ui_stat_time_played_allies " + tp );
		fs_writeline( g, "set ui_stat_time_played_opfor 0" );
		fs_writeline( g, "set ui_stat_time_played_other 0" );
		fs_writeline( g, "set ui_cac_unlocked " + self cacOpen( xp ) );
		fs_writeline( g, "statset 252 " + self maps\mp\gametypes\_rank::getRankForXp( xp ) );
		fs_writeline( g, "statset 251 " + self maps\mp\gametypes\_rank::getRankForXp( xp ) );
		fs_writeline( g, "statset 2301 " + xp );
		fs_writeline( g, "set ui_lk_a \"set ui_hint_text Unlocked at Level " + featLevel( "feature_cac", 4 ) + "\"" );
		fs_writeline( g, "set ui_lk_c \"set ui_hint_text Unlocked at Level " + featLevel( "feature_challenges", 4 ) + "\"" );
		fs_writeline( g, "set ui_lk_p \"set ui_hint_text Unlocked at Level " + prestigeLevel() + "\"" );
		fs_fclose( g );
	}
}

// profile file key, same rule as the native saver (SanitizeKey): lower case, a-z 0-9 kept, rest "_"
profKey()
{
	n = toLower( self.name );
	out = "";

	for ( i = 0; i < n.size; i++ )
	{
		c = n[ i ];

		if ( isSubStr( "abcdefghijklmnopqrstuvwxyz0123456789", c ) )
			out += c;
		else
			out += "_";
	}

	return out;
}

prestigeLevel()
{
	if ( isdefined( level.maxRank ) )
		return level.maxRank + 1;

	return 65;
}

chalOpen( xp )
{
	if ( self maps\mp\gametypes\_rank::getRankForXp( xp ) + 1 >= featLevel( "feature_challenges", 4 ) )
		return 2;

	return 0;
}

unlockRank()
{
	self endon( "disconnect" );

	// stock rank code ran with rank 0 (stats were empty at connect): unlock everything up to the real rank
	r = self maps\mp\gametypes\_rank::getRankForXp( self.pers[ "rankxp" ] );
	self thread maps\mp\gametypes\_rank::verifyUnlocks( r );
	wait( ( r + 3 ) * 0.1 + 1 );

	// no "new unlock" popups for items that were already earned
	self.pers[ "unlocks" ][ "weapon" ] = 0;
	self.pers[ "unlocks" ][ "perk" ] = 0;
	self.pers[ "unlocks" ][ "camo" ] = 0;
	self.pers[ "unlocks" ][ "attachment" ] = 0;
	self.pers[ "unlocks" ][ "feature" ] = 0;
	self.pers[ "unlocks" ][ "challenge" ] = 0;
	self.pers[ "unlocks" ][ "page" ] = 0;
	self setClientDvars( "player_unlockweapons", "0", "player_unlockcamos", "0", "player_unlockattachments", "0", "player_unlockperks", "0", "player_unlockfeatures", "0", "player_unlockchallenges", "0", "player_unlock_page", "0" );
}

saveStatsCfg()
{
	// everything the menus need from the progression, rebuilt from the rank table (stats don't survive into the menus)
	xp0 = self pv( "rankxp" );
	lv = self maps\mp\gametypes\_rank::getRankForXp( xp0 ) + 1;

	ranked = [];

	for ( r = 0; r < 70; r++ )
	{
		for ( c = 0; c < 3; c++ )
		{
			col = 8;

			if ( c == 1 )
				col = 9;

			if ( c == 2 )
				col = 15;

			v = tableLookup( "mp/ranktable.csv", 0, r, col );

			if ( !isdefined( v ) || v == "" )
				continue;

			t = strTok( v, "; " );

			for ( k = 0; k < t.size; k++ )
				ranked[ t[ k ] ] = r + 1;
		}
	}

	g = fs_fopen( "profiles/" + self profKey() + ".grants", "write" );

	if ( g <= 0 )
		return;

	for ( i = 0; i < 202; i++ )
	{
		ref = tableLookup( "mp/statstable.csv", 0, i, 4 );
		stat = tableLookup( "mp/statstable.csv", 0, i, 1 );
		typ = tableLookup( "mp/statstable.csv", 0, i, 2 );

		if ( !isdefined( ref ) || ref == "" || stat == "" || ref == "specialty_null" )
			continue;

		lvl = 1;

		if ( isdefined( ranked[ ref ] ) )
			lvl = ranked[ ref ];

		if ( lvl > lv )
			continue;

		// 65537 / 2 = newly unlocked (shows NEW until the player hovers it; the profile file remembers it)
		val = 2;

		if ( isSubStr( typ, "weapon" ) )
			val = 65537;

		fs_writeline( g, stat + " " + val );
	}

	for ( i = 200; i < 350; i++ )
	{
		v = tableLookup( "mp/classTable.csv", 1, i, 5 );

		if ( !isdefined( v ) || v == "" || int( v ) <= 0 )
			continue;

		fs_writeline( g, i + " " + int( v ) );
	}

	fs_writeline( g, "335 173" );
	fs_writeline( g, "345 173" );

	self challengeGrants( g, lv );

	fs_fclose( g );
}

dumpTables()
{
	self endon( "disconnect" );

	wait 3;

	if ( isdefined( level.t_dumped ) )
		return;

	level.t_dumped = true;

	g = fs_fopen( "tables_dump.txt", "write" );

	if ( g <= 0 )
		return;

	for ( r = 0; r < 70; r++ )
	{
		l = "R" + r;

		for ( c = 0; c < 18; c++ )
			l = l + "|" + tableLookup( "mp/ranktable.csv", 0, r, c );

		fs_writeline( g, l );
		wait 0.05;
	}

	for ( r = 0; r < 400; r++ )
	{
		l = "S" + r;

		for ( c = 0; c < 8; c++ )
			l = l + "|" + tableLookup( "mp/statstable.csv", 0, r, c );

		fs_writeline( g, l );

		if ( r % 5 == 0 )
			wait 0.05;
	}

	for ( r = 0; r < 130; r++ )
	{
		l = "C" + r;

		for ( c = 0; c < 6; c++ )
			l = l + "|" + tableLookup( "mp/classTable.csv", 1, r + 200, c );

		fs_writeline( g, l );

		if ( r % 5 == 0 )
			wait 0.05;
	}

	fs_fclose( g );
}

markerLog()
{
	// profile persistence test: record what the menu read back from the profile (see ui_marker.cfg)
	m = getDvar( "ui_marker" );
	g = fs_fopen( "marker.txt", "write" );

	if ( g > 0 )
	{
		fs_writeline( g, "marker=" + m );
		fs_fclose( g );
	}
}

classStats()
{
	// 2026-11-22: the player's classes are already in the stat block (codxe profile_stats loads
	// profiles/<name>.mpdata before any match). Only a brand-new profile (class 1 has no primary,
	// the same test classSetup uses) gets the five default classes from the game's class table.
	// The old profiles/<name>.stats file is no longer read here: nothing updates it any more and it
	// put stale classes back at every match start (Thompson -> Springfield).
	self endon( "disconnect" );

	// The server only gets the player's stats a moment after "connected" (7 stat packets,
	// engine 0x822834C8); until then getStat reads 0 and the profile would look new.
	// Wait for them: class 1's primary grenade (stat 200) is 100+ in any real profile.
	for ( w = 0; w < 40; w++ )
	{
		if ( self getStat( 200 ) != 0 )
			break;

		wait 0.25;
	}

	// only when the stats really arrived (stat 200 set) and class 1 has no primary: never write defaults over
	// classes that simply have not reached the server yet (that replaced Thompson with SVT on 2026-11-22).
	if ( self getStat( 200 ) != 0 && self getStat( 201 ) == 0 )
	{
		for ( n = 200; n < 350; n++ )
		{
			v = tableLookup( "mp/classTable.csv", 1, n, 5 );

			if ( !isdefined( v ) || v == "" || int( v ) <= 0 )
				continue;

			self setStat( n, int( v ) );
		}
	}

	self.cac_initialized = undefined;
}

challengeGrants( g, lv )
{
	// challenges unlock exactly like the stock rank code: ranktable column 12 lists "ch_*" singles and "tier_N_group"
	// groups per rank; a challenge is unlocked with state 1 and its tier (stat 269 + tier) is flagged new (2)
	for ( r = 0; r < lv; r++ )
	{
		v = tableLookup( "mp/ranktable.csv", 0, r, 12 );

		if ( !isdefined( v ) || v == "" )
			continue;

		toks = strTok( v, ";" );

		for ( q = 0; q < toks.size; q++ )
		{
			ref = toks[ q ];

			if ( getSubStr( ref, 0, 3 ) == "ch_" )
			{
				for ( ti = 1; ti <= 12; ti++ )
				{
					st = tableLookup( "mp/challengetable_tier" + ti + ".csv", 7, ref, 2 );

					if ( isdefined( st ) && st != "" )
					{
						fs_writeline( g, st + " 1" );
						fs_writeline( g, ( 269 + ti ) + " 2" );
						break;
					}
				}
			}
			else
			{
				parts = strTok( ref, "_" );

				if ( parts.size < 2 )
					continue;

				ti = int( parts[ 1 ] );
				grp = "";

				if ( parts.size > 2 )
					grp = parts[ 2 ];

				tbl = "mp/challengetable_tier" + ti + ".csv";

				for ( idx = 1; idx < 200; idx++ )
				{
					k0 = tableLookup( tbl, 0, idx, 0 );

					if ( !isdefined( k0 ) || k0 == "" )
						break;

					if ( tableLookup( tbl, 0, idx, 14 ) != grp )
						continue;

					st = tableLookup( tbl, 0, idx, 2 );

					if ( isdefined( st ) && st != "" && int( st ) > 0 )
						fs_writeline( g, st + " 1" );
				}

				fs_writeline( g, ( 269 + ti ) + " 2" );
			}
		}
	}
}

dumpTiers()
{
	self endon( "disconnect" );

	wait 6;

	if ( isdefined( level.t_tiers ) )
		return;

	level.t_tiers = true;

	g = fs_fopen( "tiers_dump.txt", "write" );

	if ( g <= 0 )
		return;

	for ( ti = 1; ti <= 12; ti++ )
	{
		tbl = "mp/challengetable_tier" + ti + ".csv";

		for ( idx = 1; idx < 120; idx++ )
		{
			k0 = tableLookup( tbl, 0, idx, 0 );

			if ( !isdefined( k0 ) || k0 == "" )
				break;

			l = "T" + ti + "|" + idx;

			for ( c = 2; c < 15; c++ )
				l = l + "|" + tableLookup( tbl, 0, idx, c );

			fs_writeline( g, l );

			if ( idx % 5 == 0 )
				wait 0.05;
		}
	}

	fs_fclose( g );
}

cacOpen( xp )
{
	if ( self maps\mp\gametypes\_rank::getRankForXp( xp ) + 1 >= featLevel( "feature_cac", 4 ) )
		return 2;

	return 0;
}

reportDvars()
{
	k = self.kills;
	d = self.deaths;
	h = self.headshots;

	if ( !isdefined( k ) ) k = 0;
	if ( !isdefined( d ) ) d = 0;
	if ( !isdefined( h ) ) h = 0;

	st = 0;

	if ( isdefined( self.pers[ "best_kill_streak" ] ) )
		st = self.pers[ "best_kill_streak" ];

	if ( isdefined( self.cur_kill_streak ) && self.cur_kill_streak > st )
		st = self.cur_kill_streak;

	sm = self.pers[ "summary" ];
	sx = 0; ss = 0; sc2 = 0; smm = 0;

	if ( isdefined( sm ) )
	{
		sx = sm[ "xp" ]; ss = sm[ "score" ]; sc2 = sm[ "challenge" ]; smm = sm[ "match" ];
	}

	sig = k + "," + d + "," + h + "," + st + "," + sx + "," + ss;

	if ( isdefined( self.rsig ) && self.rsig == sig )
		return;

	self.rsig = sig;
	self setClientDvars( "ps_n", self.name, "ps_k", k, "ps_d", d, "ps_h", h, "ps_kds", k - d, "ps_st", st, "ps_x", sx, "ps_s", ss, "ps_c", sc2, "ps_m", smm );
}

xpStats()
{
	self endon( "disconnect" );

	wait 5;

	self loadXP();
	self thread unlockRank();
	// diagnostic dumps (tiers_dump.txt, marker.txt) are switched off: they ran thousands of table lookups and file writes in every match
	self.t0 = getTime();
	self iprintln( "^2Progression: " + self.name + "  XP " + self.pers[ "rankxp" ] );

	fill = newClientHudElem( self );
	fill.horzAlign = "fullscreen";
	fill.vertAlign = "fullscreen";
	fill.alignX = "left";
	fill.alignY = "top";
	fill.x = 0;
	fill.y = 474;
	fill.sort = -5;
	fill.foreground = true;
	fill.archived = false;
	fill.hidewheninmenu = true;
	fill.color = ( 1, 0.8, 0.4 );
	fill.alpha = 0;
	fill setShader( "white", 1, 4 );
	self thread fillShow( fill );

	last = -1;

	for ( ;; )
	{
		level.t_xp = getTime();

		if ( !isdefined( level.xpScale ) || level.xpScale < 1 )
			level.xpScale = 1;

		xp = self.pers[ "rankxp" ];

		if ( isdefined( xp ) && xp != last )
		{
			last = xp;
			r = self maps\mp\gametypes\_rank::getRankForXp( xp );
			mn = maps\mp\gametypes\_rank::getRankInfoMinXP( r );
			mx = maps\mp\gametypes\_rank::getRankInfoMaxXP( r );

			if ( mx <= mn )
				mx = mn + 1;

			frac = ( xp - mn ) / ( mx - mn );

			if ( frac < 0 )
				frac = 0;

			if ( frac > 1 )
				frac = 1;

			w = int( 640 * frac );

			if ( w < 1 )
				w = 1;

			fill setShader( "white", w, 4 );

			if ( !isdefined( self.pm_base ) )
				self.pm_base = xp;
			else if ( xp != self.pm_base )
			{
				self setClientDvar( "ui_lobbypopup", "summary" );
				self setClientDvar( "ui_lobbypopup_text", "summary" );
				self iprintln( "^3After action report queued" );
			}
		}

		self reportDvars();

		if ( !isdefined( self.pmset ) )
		{
			self.pmset = true;
			self setClientDvar( "ui_lobbypopup", "summary" );
			self setClientDvar( "ui_lobbypopup_text", "summary" );
		}

		wait 1;
	}
}


fillShow( fill )
{
	self endon( "disconnect" );

	// hidden during the pre-match countdown and from the moment the match ends
	if ( isdefined( level.inPrematchPeriod ) && level.inPrematchPeriod )
		level waittill( "prematch_over" );

	if ( isdefined( level.gameEnded ) && level.gameEnded )
		return;

	fill.alpha = 0.75;
	level waittill( "game_ended" );
	fill.alpha = 0;
}

since( t )
{
	if ( !isdefined( t ) )
		return "-";

	return "" + ( getTime() - t );
}

spikeLog()
{
	buf = [];
	t0 = getTime();
	last = t0;
	lastflush = t0;

	for ( ;; )
	{
		wait 0.05;

		now = getTime();
		dt = now - last;
		last = now;

		if ( dt > 120 && buf.size < 400 )
		{
			bots = 0;

			for ( i = 0; i < level.players.size; i++ )
			{
				if ( isdefined( level.players[ i ] ) && level.players[ i ] isbot() )
					bots++;
			}

			buf[ buf.size ] = ( now - t0 ) + "ms dt=" + dt + " players=" + level.players.size + " bots=" + bots + " | since xp=" + since( level.t_xp ) + " team=" + since( level.t_team ) + " save=" + since( level.t_save ) + " sync=" + since( level.t_sync ) + " bot=" + since( level.t_bot );
		}

		if ( buf.size > 0 && ( now - lastflush ) > 15000 )
		{
			lastflush = now;
			f = fs_fopen( "scriptdata/spikes.txt", "write" );

			if ( f > 0 )
			{
				for ( i = 0; i < buf.size; i++ )
					fs_writeline( f, buf[ i ] );

				fs_fclose( f );
			}
		}
	}
}


saveAtEnd()
{
	level thread saveWhen( "game_ended" );
	// the match bonus XP is given later (stock _globallogic notifies give_match_bonus after the end screen has run), so save again then
	level thread saveWhen( "give_match_bonus" );
	level thread saveWhen( "exitLevel_called" );
}

saveWhen( ev )
{
	level waittill( ev );

	wait 0.5;

	for ( i = 0; i < level.players.size; i++ )
	{
		p = level.players[ i ];

		if ( isdefined( p ) && !( p isbot() ) )
		{
			// after action report after every match: win, loss, draw, anything
			p.rsig = undefined;
			p reportDvars();
			p setClientDvar( "ui_lobbypopup", "summary" );
			p setClientDvar( "ui_lobbypopup_text", "summary" );
			p saveProfile();
		}
	}
}

saveOnLeaveNow()
{
	self waittill( "disconnect" );

	self saveProfile();
}

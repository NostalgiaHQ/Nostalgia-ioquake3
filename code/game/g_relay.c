/*
===========================================================================
Copyright (C) 2026 Nostalgia

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//
// g_relay.c -- Nostalgia Server's admins. The program that runs this server keeps the admins and the bans, and decides
// who may do what: the game only tells it who is here and what they ask, on the console, and carries out what it says.
//
// It starts the server with a secret in nostalgia_relay, and each line for it starts with that secret, so no name and no
// chat can pass for one. Without the secret nothing here does anything.
//
//   <secret> player <slot> <bot> "<browser's key>" "<game's key>" "<name>"   joined, or changed their name
//   <secret> begin <slot>                                                    is in the game, also on each new map
//   <secret> leave <slot>
//   <secret> said <slot> <command>                                           "admin <code>" or "oa_...", as they sent it

#include "g_local.h"

#define RELAY_TEXT	200

static char		relaySecret[64];

void Cmd_Kill_f( gentity_t *ent );

void G_InitRelay( void ) {
	trap_Cvar_VariableStringBuffer( "nostalgia_relay", relaySecret, sizeof( relaySecret ) );
}

// On one line, in one pair of quotes.
static void Relay_Plain( const char *in, char *out, int size ) {
	int		i;

	for ( i = 0; in[i] && i < size - 1; i++ ) {
		out[i] = ( in[i] < ' ' || in[i] > '~' || in[i] == '"' ) ? '?' : in[i];
	}
	out[i] = '\0';
}

void G_RelayPlayer( int clientNum ) {
	gentity_t	*ent;
	char		userinfo[MAX_INFO_STRING];
	char		browser[64];
	char		key[64];
	char		name[MAX_NETNAME];

	if ( !relaySecret[0] ) {
		return;
	}
	ent = &g_entities[clientNum];
	trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );
	Relay_Plain( Info_ValueForKey( userinfo, "_oa" ), browser, sizeof( browser ) );
	Relay_Plain( Info_ValueForKey( userinfo, "cl_guid" ), key, sizeof( key ) );
	Relay_Plain( ent->client->pers.netname, name, sizeof( name ) );
	G_Printf( "%s player %i %i \"%s\" \"%s\" \"%s\"\n", relaySecret, clientNum,
		( ent->r.svFlags & SVF_BOT ) ? 1 : 0, browser, key, name );
}

void G_RelayBegin( int clientNum ) {
	if ( relaySecret[0] ) {
		G_Printf( "%s begin %i\n", relaySecret, clientNum );
	}
}

void G_RelayLeave( int clientNum ) {
	if ( relaySecret[0] ) {
		G_Printf( "%s leave %i\n", relaySecret, clientNum );
	}
}

// Whether a player's command is one for the admins' program, which it then has. In the chat it is "/admin <code>", which
// nobody else sees.
qboolean G_RelayCommand( int clientNum, const char *cmd ) {
	char	text[RELAY_TEXT];
	int		skip;

	if ( !relaySecret[0] ) {
		return qfalse;
	}
	if ( !Q_stricmp( cmd, "say" ) || !Q_stricmp( cmd, "say_team" ) ) {
		Relay_Plain( ConcatArgs( 1 ), text, sizeof( text ) );
		if ( Q_stricmpn( text, "/admin", 6 ) || ( text[6] && text[6] != ' ' ) ) {
			return qfalse;
		}
		skip = 1;
	} else if ( !Q_stricmp( cmd, "admin" ) || !Q_stricmpn( cmd, "oa_", 3 ) ) {
		Relay_Plain( ConcatArgs( 0 ), text, sizeof( text ) );
		skip = 0;
	} else {
		return qfalse;
	}
	G_Printf( "%s said %i %s\n", relaySecret, clientNum, text + skip );
	return qtrue;
}

// The player in the slot a console command names, or NULL when nobody is there.
static gentity_t *Relay_Player( int arg ) {
	char	text[MAX_TOKEN_CHARS];
	int		slot;

	trap_Argv( arg, text, sizeof( text ) );
	slot = atoi( text );
	if ( text[0] < '0' || text[0] > '9' || slot >= level.maxclients
		|| level.clients[slot].pers.connected == CON_DISCONNECTED ) {
		return NULL;
	}
	return &g_entities[slot];
}

// oa_vote <who asks> <map>: the game's own vote on a map, with the asker's yes, also when they only watch.
static void Relay_Vote( void ) {
	gentity_t	*ent;
	char		map[MAX_QPATH];
	int			i;

	ent = Relay_Player( 1 );
	if ( !ent ) {
		return;
	}
	if ( level.voteTime || level.voteExecuteTime || level.intermissiontime ) {
		trap_SendServerCommand( ent - g_entities, level.intermissiontime
			? "cp \"The match has ended: start the vote on the next one\n\""
			: "cp \"A vote is going on already\n\"" );
		return;
	}
	trap_Argv( 2, map, sizeof( map ) );
	Com_sprintf( level.voteString, sizeof( level.voteString ), "map %s", map );
	Q_strncpyz( level.voteDisplayString, level.voteString, sizeof( level.voteDisplayString ) );
	trap_SendServerCommand( -1, va( "print \"%s" S_COLOR_WHITE " called a vote.\n\"", ent->client->pers.netname ) );

	level.voteTime = level.time;
	level.voteYes = 1;
	level.voteNo = 0;
	for ( i = 0; i < level.maxclients; i++ ) {
		level.clients[i].ps.eFlags &= ~EF_VOTED;
	}
	ent->client->ps.eFlags |= EF_VOTED;

	trap_SetConfigstring( CS_VOTE_TIME, va( "%i", level.voteTime ) );
	trap_SetConfigstring( CS_VOTE_STRING, level.voteDisplayString );
	trap_SetConfigstring( CS_VOTE_YES, va( "%i", level.voteYes ) );
	trap_SetConfigstring( CS_VOTE_NO, va( "%i", level.voteNo ) );
}

// The program's commands, on the server's console:
//   oa_send <slot> "<line>"    a line for the player's page, which the game itself passes over
//   oa_tell <slot> "<text>"    text in the middle of the player's picture
//   oa_drop <slot> "<reason>"  off the server
//   oa_slay <slot>
//   oa_vote <slot> <map>
qboolean G_RelayConsole( const char *cmd ) {
	gentity_t	*ent;
	char		text[MAX_TOKEN_CHARS];

	if ( !relaySecret[0] || Q_stricmpn( cmd, "oa_", 3 ) ) {
		return qfalse;
	}
	if ( !Q_stricmp( cmd, "oa_vote" ) ) {
		Relay_Vote();
		return qtrue;
	}
	ent = Relay_Player( 1 );
	if ( !ent ) {
		return qtrue;
	}
	trap_Argv( 2, text, sizeof( text ) );
	if ( !Q_stricmp( cmd, "oa_send" ) ) {
		trap_SendServerCommand( ent - g_entities, va( "oa \"%s\"", text ) );
	} else if ( !Q_stricmp( cmd, "oa_tell" ) ) {
		trap_SendServerCommand( ent - g_entities, va( "cp \"%s\n\"", text ) );
	} else if ( !Q_stricmp( cmd, "oa_drop" ) ) {
		trap_DropClient( ent - g_entities, text );
	} else if ( !Q_stricmp( cmd, "oa_slay" ) && ent->client->pers.connected == CON_CONNECTED ) {
		Cmd_Kill_f( ent );
	}
	return qtrue;
}

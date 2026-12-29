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
// cl_web.c -- tells the page around the canvas what a HUD of its own needs (NOSTALGIA.md)

#ifdef __EMSCRIPTEN__

#include "client.h"
#include <emscripten.h>

EM_JS_DEPS( web_hud, "$UTF8ToString" );

EM_JS( int, Web_WantsHud, ( void ), {
	return Module.onSnap ? 1 : 0;
} );

EM_JS( void, Web_Snap, ( const int *values, int count ), {
	Module.onSnap( HEAP32.subarray( values >> 2, ( values >> 2 ) + count ) );
} );

EM_JS( void, Web_Event, ( int event, int parm, int other, int other2 ), {
	if ( Module.onEvent ) Module.onEvent( event, parm, other, other2 );
} );

EM_JS( void, Web_Config, ( int index, const char *text ), {
	if ( Module.onConfig ) Module.onConfig( index, UTF8ToString( text ) );
} );

EM_JS( void, Web_ServerCommand, ( const char *text ), {
	if ( Module.onServerCommand ) Module.onServerCommand( UTF8ToString( text ) );
} );

// The page checks this number first: raise it when a value below moves.
#define WEB_SNAP_VERSION	1
#define WEB_SNAP_HEADER		16

// Everything the page may ask about but the models' and sounds' names.
static qboolean CL_WebWantsConfigstring( int index )
{
	return index < CS_MODELS || ( index >= CS_PLAYERS && index < CS_PLAYERS + MAX_CLIENTS );
}

void CL_WebConfigstring( int index )
{
	if( Web_WantsHud() && CL_WebWantsConfigstring( index ) )
		Web_Config( index, cl.gameState.stringData + cl.gameState.stringOffsets[index] );
}

// A new map: -1 tells the page to forget the last one's.
void CL_WebGamestate( void )
{
	int	i;

	if( !Web_WantsHud() )
		return;

	Web_Config( -1, "" );
	for( i = 0; i < CS_MAX; i++ )
	{
		if( cl.gameState.stringOffsets[i] )
			CL_WebConfigstring( i );
	}
}

// A command the game's code is about to take: chat, a message for the middle of the screen, the scores.
void CL_WebServerCommand( const char *text )
{
	if( Web_WantsHud() )
		Web_ServerCommand( text );
}

// An event entity stays in the snapshots for EVENT_VALID_MSEC. It is new when the last snapshot read didn't have it.
static void CL_WebEvents( const clSnapshot_t *snap )
{
	static byte	seen[MAX_GENTITIES];
	byte		now[MAX_GENTITIES];
	int			i;

	Com_Memset( now, 0, sizeof( now ) );
	for( i = 0; i < snap->numEntities; i++ )
	{
		const entityState_t	*state = &cl.parseEntities[( snap->parseEntitiesNum + i ) & ( MAX_PARSE_ENTITIES - 1 )];
		int					event = ( state->eType - ET_EVENTS ) & ~EV_EVENT_BITS;

		if( state->eType <= ET_EVENTS )
			continue;
		if( event != EV_OBITUARY && event != EV_GLOBAL_ITEM_PICKUP && event != EV_GLOBAL_TEAM_SOUND )
			continue;

		now[state->number] = event;
		if( seen[state->number] != event )
			Web_Event( event, state->eventParm, state->otherEntityNum, state->otherEntityNum2 );
	}
	Com_Memcpy( seen, now, sizeof( seen ) );
}

// Once a frame: the newest snapshot, when the page hasn't had it.
void CL_WebHud( void )
{
	static int				lastMessage = -1;
	int						values[WEB_SNAP_HEADER + MAX_STATS + MAX_PERSISTANT + MAX_POWERUPS + MAX_WEAPONS];
	int						*next = values;
	const playerState_t		*ps = &cl.snap.ps;

	if( clc.state != CA_ACTIVE || !cl.snap.valid || !cgvm )
	{
		lastMessage = -1;
		return;
	}
	if( cl.snap.messageNum == lastMessage || !Web_WantsHud() )
		return;
	lastMessage = cl.snap.messageNum;

	CL_WebEvents( &cl.snap );

	*next++ = WEB_SNAP_VERSION;
	*next++ = cl.snap.serverTime;
	*next++ = clc.clientNum;
	*next++ = ps->clientNum;
	*next++ = ps->pm_type;
	*next++ = ps->pm_flags;
	*next++ = ps->weapon;
	*next++ = cl.cgameUserCmdValue;
	*next++ = VM_Call( cgvm, CG_CROSSHAIR_PLAYER );
	*next++ = ps->eventSequence;
	*next++ = ps->events[0];
	*next++ = ps->events[1];
	*next++ = ps->eventParms[0];
	*next++ = ps->eventParms[1];
	*next++ = ps->externalEvent;
	*next++ = ps->externalEventParm;
	Com_Memcpy( next, ps->stats, sizeof( ps->stats ) );
	next += MAX_STATS;
	Com_Memcpy( next, ps->persistant, sizeof( ps->persistant ) );
	next += MAX_PERSISTANT;
	Com_Memcpy( next, ps->powerups, sizeof( ps->powerups ) );
	next += MAX_POWERUPS;
	Com_Memcpy( next, ps->ammo, sizeof( ps->ammo ) );
	next += MAX_WEAPONS;

	Web_Snap( values, next - values );
}

#endif

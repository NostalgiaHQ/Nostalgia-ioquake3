/*
===========================================================================
Copyright (C) 2026 Nostalgia

This file is part of Nostalgia's fork of ioquake3, and is free software under the terms of the GNU General Public
License, version 2 or (at your option) any later version. See COPYING.txt.
===========================================================================
*/
//
// cg_signs.c -- pictures on the walls, which the pack of a Nostalgia server adds to a map
//
// The pack holds signs/<map>.txt, with a line for each sign:
//
//   x y z  pitch yaw roll  width height  light
//
// the centre of the picture on the wall, the angles it faces out along, its size in game units and how bright it is
// drawn, 1 to 255. The picture is the shader nostalgia/sign, from the same pack. A game without the file has no signs.

#include "cg_local.h"

#define	MAX_SIGNS			8
#define	MAX_SIGNS_FILE		2048
// how far the picture hangs off its wall
#define	SIGN_GAP			1.0f

static polyVert_t	signs[MAX_SIGNS][4];
static int			numSigns;
static qhandle_t	signShader;

/*
=================
CG_SignNumbers

Reads a sign's numbers, or returns qfalse at the end of the file. A line that stops short is no sign.
=================
*/
static qboolean CG_SignNumbers( char **text, float *values, int count ) {
	int		i;
	char	*token;

	for ( i = 0 ; i < count ; i++ ) {
		token = COM_ParseExt( text, i == 0 ? qtrue : qfalse );
		if ( !token[0] ) {
			return qfalse;
		}
		values[i] = atof( token );
	}
	return qtrue;
}

/*
=================
CG_PlaceSign
=================
*/
static void CG_PlaceSign( polyVert_t *verts, const float *values ) {
	static const float	corners[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };
	vec3_t		forward, right, up;
	int			i, light;

	AngleVectors( values + 3, forward, right, up );
	light = (int)Com_Clamp( 1, 255, values[8] );

	for ( i = 0 ; i < 4 ; i++ ) {
		// the picture's left is on the right of the way it faces
		VectorMA( values, SIGN_GAP, forward, verts[i].xyz );
		VectorMA( verts[i].xyz, -corners[i][0] * values[6] * 0.5f, right, verts[i].xyz );
		VectorMA( verts[i].xyz, corners[i][1] * values[7] * 0.5f, up, verts[i].xyz );
		verts[i].st[0] = ( corners[i][0] + 1 ) * 0.5f;
		verts[i].st[1] = ( 1 - corners[i][1] ) * 0.5f;
		verts[i].modulate[0] = light;
		verts[i].modulate[1] = light;
		verts[i].modulate[2] = light;
		verts[i].modulate[3] = 255;
	}
}

/*
=================
CG_LoadSigns

Called once for each map, after the map itself is loaded
=================
*/
void CG_LoadSigns( void ) {
	char			map[MAX_QPATH];
	char			text[MAX_SIGNS_FILE];
	char			*at;
	float			values[9];
	fileHandle_t	file;
	int				length;

	numSigns = 0;

	COM_StripExtension( COM_SkipPath( cgs.mapname ), map, sizeof( map ) );
	length = trap_FS_FOpenFile( va( "signs/%s.txt", map ), &file, FS_READ );
	if ( !file ) {
		return;
	}
	if ( length <= 0 || length >= sizeof( text ) ) {
		trap_FS_FCloseFile( file );
		return;
	}
	trap_FS_Read( text, length, file );
	text[length] = 0;
	trap_FS_FCloseFile( file );

	at = text;
	while ( numSigns < MAX_SIGNS && CG_SignNumbers( &at, values, ARRAY_LEN( values ) ) ) {
		CG_PlaceSign( signs[numSigns], values );
		numSigns++;
	}

	signShader = trap_R_RegisterShader( "nostalgia/sign" );
	if ( !signShader ) {
		numSigns = 0;
	}
}

/*
=================
CG_AddSigns

Called for each frame, as the scene starts empty
=================
*/
void CG_AddSigns( void ) {
	int		i;

	for ( i = 0 ; i < numSigns ; i++ ) {
		trap_R_AddPolyToScene( signShader, 4, signs[i] );
	}
}

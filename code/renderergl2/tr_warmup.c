/*
===========================================================================
Copyright (C) 2026 Nostalgia's contributors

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
// tr_warmup.c -- draws every kind of surface a map can show once, while it loads
//
// A browser's graphics driver finishes a program only when it first draws with it, once for each blend mode and vertex
// layout it is used with. In a game that stops the picture for up to a second. So before a map begins, each such kind
// is drawn once, inside one pixel that the next frame covers.

#include "tr_local.h"

#ifdef __EMSCRIPTEN__

#define MAX_WARM_KINDS 2048

typedef enum {
	WARM_WORLD,			// the map's own surfaces
	WARM_DOOR,			// the map's moving parts
	WARM_POLY,			// marks and particles
	WARM_SPRITE,		// sprites, beams and pictures
	WARM_MODEL,			// models of one frame
	WARM_ANIMATED_MODEL	// models of several frames
} warmUse_t;

static unsigned int warmKinds[MAX_WARM_KINDS];
static int numWarmKinds;

static unsigned int R_WarmHash( unsigned int hash, unsigned int value ) {
	return ( hash ^ value ) * 16777619u + ( value >> 16 );
}

/*
=============
R_NewWarmKind

Says whether nothing drawn so far used the same programs, blend modes and vertex layout.
=============
*/
static qboolean R_NewWarmKind( const shader_t *shader, warmUse_t use, int surfaceType, qboolean fog ) {
	unsigned int hash = 2166136261u;
	int i;

	hash = R_WarmHash( hash, use );
	hash = R_WarmHash( hash, surfaceType );
	hash = R_WarmHash( hash, fog ? 1 + shader->fogPass : 0 );
	hash = R_WarmHash( hash, backEnd.depthFill );
	hash = R_WarmHash( hash, shader->isSky );
	hash = R_WarmHash( hash, shader->vertexAttribs );
	hash = R_WarmHash( hash, shader->numDeforms ? 1 + shader->deforms[0].deformation : 0 );
	hash = R_WarmHash( hash, shader->sort <= SS_OPAQUE );
	hash = R_WarmHash( hash, shader->surfaceFlags & ( SURF_NODLIGHT | SURF_SKY ) );

	for ( i = 0; i < MAX_SHADER_STAGES && shader->stages[i]; i++ ) {
		const shaderStage_t *stage = shader->stages[i];

		hash = R_WarmHash( hash, (unsigned int)(intptr_t)stage->glslShaderGroup );
		hash = R_WarmHash( hash, stage->glslShaderIndex );
		hash = R_WarmHash( hash, stage->stateBits );
		hash = R_WarmHash( hash, stage->rgbGen == CGEN_LIGHTING_DIFFUSE );
		hash = R_WarmHash( hash, stage->alphaGen == AGEN_LIGHTING_SPECULAR || stage->alphaGen == AGEN_PORTAL );
		hash = R_WarmHash( hash, stage->bundle[0].tcGen != TCGEN_TEXTURE || stage->bundle[0].numTexMods );
		hash = R_WarmHash( hash, stage->adjustColorsForFog != ACFF_NONE );
	}

	for ( i = 0; i < numWarmKinds; i++ ) {
		if ( warmKinds[i] == hash ) {
			return qfalse;
		}
	}

	if ( numWarmKinds == MAX_WARM_KINDS ) {
		return qfalse;
	}

	warmKinds[numWarmKinds++] = hash;
	return qtrue;
}

// the depth pass draws only what nothing shows through
static qboolean R_WarmsNow( const shader_t *shader ) {
	return shader->stages[0] && shader != tr.shadowShader
		&& ( !backEnd.depthFill || shader->sort == SS_OPAQUE || shader->sort == SS_PORTAL );
}

static void RB_WarmWorldSurface( msurface_t *surface, warmUse_t use ) {
	const shader_t *shader = surface->shader->remappedShader ? surface->shader->remappedShader : surface->shader;
	surfaceType_t type = *surface->data;

	if ( type != SF_FACE && type != SF_GRID && type != SF_TRIANGLES ) {
		return;
	}

	if ( !R_WarmsNow( shader ) || !R_NewWarmKind( shader, use, type, surface->fogIndex != 0 ) ) {
		return;
	}

	RB_BeginSurface( surface->shader, surface->fogIndex, surface->cubemapIndex );
	rb_surfaceTable[type]( surface->data );
	tess.dlightBits = 1;
	RB_EndSurface();
}

static void RB_WarmQuad( shader_t *shader, warmUse_t use, int fogNum ) {
	static const glIndex_t indexes[6] = { 3, 0, 2, 2, 0, 1 };

	if ( !R_NewWarmKind( shader, use, SF_POLY, fogNum != 0 ) ) {
		return;
	}

	RB_BeginSurface( shader, fogNum, 0 );
	Com_Memset( tess.xyz, 0, 4 * sizeof( tess.xyz[0] ) );
	Com_Memset( tess.normal, 0, 4 * sizeof( tess.normal[0] ) );
	Com_Memset( tess.texCoords, 0, 4 * sizeof( tess.texCoords[0] ) );
	Com_Memset( tess.color, 0, 4 * sizeof( tess.color[0] ) );
	Com_Memcpy( tess.indexes, indexes, sizeof( indexes ) );
	tess.numVertexes = 4;
	tess.numIndexes = 6;
	RB_EndSurface();
}

static void RB_WarmModel( shader_t *shader, srfVaoMdvMesh_t *mesh, warmUse_t use, int fogNum ) {
	if ( !mesh || !R_NewWarmKind( shader, use, SF_VAO_MDVMESH, fogNum != 0 ) ) {
		return;
	}

	RB_BeginSurface( shader, fogNum, 0 );
	rb_surfaceTable[SF_VAO_MDVMESH]( mesh );
	RB_EndSurface();	// a shader that bends its surface goes the way of the map's
}

// any model will do: all of one sort have the same vertex layout
static srfVaoMdvMesh_t *R_FindWarmMesh( qboolean animated ) {
	int i;

	for ( i = 0; i < tr.numModels; i++ ) {
		const mdvModel_t *mdv = tr.models[i]->type == MOD_MESH ? tr.models[i]->mdv[0] : NULL;

		if ( mdv && mdv->numVaoSurfaces && ( mdv->numFrames > 1 ) == animated ) {
			return &mdv->vaoSurfaces[0];
		}
	}

	return NULL;
}

static void RB_WarmPass( trRefEntity_t *entity ) {
	srfVaoMdvMesh_t *still = R_FindWarmMesh( qfalse );
	srfVaoMdvMesh_t *animated = R_FindWarmMesh( qtrue );
	int numFogs = tr.world->numfogs > 1 ? 2 : 1;
	int i, j, fogNum;

	backEnd.currentEntity = &tr.worldEntity;
	for ( i = 0; i < tr.world->bmodels[0].numSurfaces; i++ ) {
		RB_WarmWorldSurface( tr.world->surfaces + tr.world->bmodels[0].firstSurface + i, WARM_WORLD );
	}

	backEnd.currentEntity = entity;
	for ( i = 1; i < tr.world->numBModels; i++ ) {
		for ( j = 0; j < tr.world->bmodels[i].numSurfaces; j++ ) {
			RB_WarmWorldSurface( tr.world->surfaces + tr.world->bmodels[i].firstSurface + j, WARM_DOOR );
		}
	}

	// the shaders of everything that isn't the map
	for ( i = 0; i < tr.numShaders; i++ ) {
		shader_t *shader = tr.shaders[i];

		if ( shader->isSky || shader->remappedShader || !R_WarmsNow( shader )
			|| ( shader->lightmapIndex != LIGHTMAP_NONE && shader->lightmapIndex != LIGHTMAP_2D ) ) {
			continue;
		}

		for ( fogNum = 0; fogNum < numFogs; fogNum++ ) {
			backEnd.currentEntity = &tr.worldEntity;
			RB_WarmQuad( shader, WARM_POLY, fogNum );

			backEnd.currentEntity = entity;
			RB_WarmQuad( shader, WARM_SPRITE, fogNum );
			RB_WarmModel( shader, still, WARM_MODEL, fogNum );
			RB_WarmModel( shader, animated, WARM_ANIMATED_MODEL, fogNum );
		}
	}
}

/*
=============
RB_WarmUp

Called at the end of a map's loading, with its models and shaders loaded and no commands waiting.
=============
*/
void RB_WarmUp( void ) {
	static trRefEntity_t entity;
	static dlight_t light;
	trRefEntity_t *oldEntity = backEnd.currentEntity;
	trRefdef_t oldRefdef;
	byte pixel[4];
	int start = ri.Milliseconds();

	if ( !tr.world ) {
		return;
	}

	oldRefdef = backEnd.refdef;
	numWarmKinds = 0;

	Com_Memset( &entity, 0, sizeof( entity ) );
	entity.e.axis[0][0] = entity.e.axis[1][1] = entity.e.axis[2][2] = 1.0f;

	Com_Memset( &light, 0, sizeof( light ) );
	light.radius = 1.0f;

	// where the game's own frames are drawn: the driver's work depends on it
	if ( glRefConfig.framebufferObject ) {
		FBO_Bind( tr.renderFbo );
	}

	backEnd.projection2D = qfalse;
	RB_SetGL2D();
	qglScissor( 0, 0, 1, 1 );

	backEnd.refdef.num_dlights = 1;
	backEnd.refdef.dlights = &light;

	if ( glRefConfig.framebufferObject && r_depthPrepass->integer ) {
		backEnd.depthFill = qtrue;
		qglColorMask( GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE );
		RB_WarmPass( &entity );
		qglColorMask( !backEnd.colorMask[0], !backEnd.colorMask[1], !backEnd.colorMask[2], !backEnd.colorMask[3] );
		backEnd.depthFill = qfalse;
	}

	RB_WarmPass( &entity );

	backEnd.refdef = oldRefdef;
	backEnd.currentEntity = oldEntity;

	// the browser only queues the draws: reading a pixel waits until they are done
	FBO_Bind( NULL );
	qglReadPixels( 0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );

	// the next picture sets the whole screen up again
	backEnd.projection2D = qfalse;

	ri.Printf( PRINT_ALL, "%i kinds of surface drawn ahead in %i msec\n", numWarmKinds, ri.Milliseconds() - start );
}

#endif

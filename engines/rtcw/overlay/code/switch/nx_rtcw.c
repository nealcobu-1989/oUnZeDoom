/*
===========================================================================
Copyright (C) 2026 oUnZe contributors (Switch and Switch 2 port)

This file is part of the oUnZe port of iortcw. It is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software Foundation; either version 3 of the
License, or (at your option) any later version. It is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General
Public License for more details.
===========================================================================
*/
// nx_rtcw.c - the console side of the engine: main() with the launcher, the frame hook (watchdog), the way out, and
// controller input the SDL layer does not give: gyro aiming, the menu pointer on the sticks, and the face buttons
// doing what menus expect (A confirms, B goes back, + is Escape everywhere), and the on-screen keyboard while a text
// field is being edited (a save's name) or, with X, in the console.

#include "../client/client.h"
#include "../sys/sys_local.h"
#include "nx_hal.h"
#include "nx_i18n.h"
#include "nx_launcher.h"

#ifdef USE_LOCAL_HEADERS
#	include "SDL.h"
#else
#	include <SDL.h>
#endif

int Sys_EngineMain( int argc, char **argv );   // iortcw's main() in sys_main.c, renamed by the port

static cvar_t *in_gyro, *in_gyroScale, *in_gyroInvertY, *in_gyroInvertX;
static int nxPadKeys[ MAX_KEYS ];   // what each pad key was sent as when it went down
static qboolean nxMenuByPad;         // the menus were last moved through with the d-pad (A then confirms what is lit)

/*
=================
Sys_SwitchFrame

Once per frame, from the main loop.
=================
*/
void Sys_SwitchFrame( void )
{
	nxhal_heartbeat();
}

/*
=================
NX_PadKey

The key a pad button sends. In menus and the console the face buttons and the d-pad act as a mouse click, Escape,
Enter and arrows; in the game they keep their own names, which ounze_pad.cfg binds. + (START) is Escape everywhere, so
it opens the menu and skips cutscenes. A button is released as the key it was pressed as. Returns 0 for no key.
=================
*/
int NX_PadKey( int key, qboolean down )
{
	int out;
	if ( key < 0 || key >= MAX_KEYS )
		return key;
	// SDL reports the face buttons by position (Xbox layout): its A is the Switch's B and its X the Switch's Y.
	// Swap them back so A, B, X and Y mean the letters printed on the controller, as ounze_pad.cfg and the
	// README expect (first console test: Y opened the keyboard meant for X and A did not confirm in the menus).
	switch ( key ) {
	case K_PAD0_A: key = K_PAD0_B; break;
	case K_PAD0_B: key = K_PAD0_A; break;
	case K_PAD0_X: key = K_PAD0_Y; break;
	case K_PAD0_Y: key = K_PAD0_X; break;
	default: break;
	}
	out = key;
	if ( !down ) {
		out = nxPadKeys[key] ? nxPadKeys[key] : key;
		nxPadKeys[key] = 0;
		return out < 0 ? 0 : out;
	}

	// After a map loads the game waits on its "pregame" screen (the mission notes) for a click on the arrow at the
	// bottom right, and takes no other key. A, Y or + there do what that arrow does (ui_main.c, uiScript playerstart:
	// fade in, g_playerstart, close the menus), then hand the controls back to the game. Console test: taking the
	// pointer onto the arrow and clicking didn't start the mission.
	if ( ( key == K_PAD0_A || key == K_PAD0_Y || key == K_PAD0_START ) && uivm && ( Key_GetCatcher() & KEYCATCH_UI ) &&
		 VM_Call( uivm, UI_GET_ACTIVE_MENU ) == UIMENU_PREGAME ) {
		if ( down ) {
			Com_Printf( "pregame: starting the mission\n" );
			Cbuf_ExecuteText( EXEC_APPEND, "fade 0 0 0 0 3\n" );
			Cvar_Set( "g_playerstart", "1" );
			VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_NONE );
		}
		out = -1;
	} else if ( key == K_PAD0_START ) {
		out = K_ESCAPE;
	} else if ( ( Key_GetCatcher() & ( KEYCATCH_UI | KEYCATCH_CONSOLE | KEYCATCH_MESSAGE ) ) || clc.state != CA_ACTIVE ) {
		qboolean console = ( Key_GetCatcher() & KEYCATCH_CONSOLE ) != 0;
		switch ( key ) {
		case K_PAD0_A:
			// A confirms. After the d-pad it is Enter, which takes the item the d-pad lit; after the stick (the
			// pointer) it is a click where the pointer is, which sliders and lists need. Console test: A clicked
			// under a pointer left elsewhere, so only Y (Enter) seemed to confirm.
			out = ( console || nxMenuByPad ) ? K_ENTER : K_MOUSE1;
			break;
		case K_PAD0_B: out = K_ESCAPE; break;
		case K_PAD0_Y: out = K_ENTER; break;
		case K_PAD0_DPAD_UP: out = K_UPARROW; nxMenuByPad = qtrue; break;
		case K_PAD0_DPAD_DOWN: out = K_DOWNARROW; nxMenuByPad = qtrue; break;
		case K_PAD0_DPAD_LEFT: out = K_LEFTARROW; nxMenuByPad = qtrue; break;
		case K_PAD0_DPAD_RIGHT: out = K_RIGHTARROW; nxMenuByPad = qtrue; break;
		case K_PAD0_LEFTSHOULDER: out = K_PGUP; break;
		case K_PAD0_RIGHTSHOULDER: out = K_PGDN; break;
		case K_PAD0_X:
			// In the console, the on-screen keyboard: its text arrives as typed characters, then Enter. In menus it
			// opens by itself when a text field is edited (NX_TextFieldKeyboard), and X does nothing.
			if ( console && !SDL_IsTextInputActive() )
				SDL_StartTextInput();
			out = -1;
			break;
		default: break;
		}
	}
	nxPadKeys[key] = out;
	return out < 0 ? 0 : out;
}

/*
=================
NX_GyroAndPointer

Gyro aiming in the game: the controller's turn rate becomes mouse movement, so the game's sensitivity and m_yaw /
m_pitch apply on top of in_gyroScale. In menus the left stick moves the pointer.
=================
*/
static void NX_GyroAndPointer( void )
{
	static int last;
	static float restX, restY;
	int now = Sys_Milliseconds();
	float dt = ( now - last ) * 0.001f;
	int catcher = Key_GetCatcher();
	last = now;
	if ( dt <= 0.0f || dt > 0.1f )
		return;

	if ( !in_gyro ) {
		in_gyro = Cvar_Get( "in_gyro", "1", CVAR_ARCHIVE );
		in_gyroScale = Cvar_Get( "in_gyroScale", "1.0", CVAR_ARCHIVE );
		in_gyroInvertY = Cvar_Get( "in_gyroInvertY", "0", CVAR_ARCHIVE );
		in_gyroInvertX = Cvar_Get( "in_gyroInvertX", "0", CVAR_ARCHIVE );
	}

	if ( catcher & KEYCATCH_UI ) {
		nx_pad p;
		float speed = 500.0f * dt;   // menu units (640 x 480) per second at full tilt
		float x, y;
		nxhal_read_pad( &p );
		x = fabs( p.lx ) > fabs( p.rx ) ? p.lx : p.rx;
		y = fabs( p.ly ) > fabs( p.ry ) ? p.ly : p.ry;
		if ( fabs( x ) < 0.15f ) x = 0;
		if ( fabs( y ) < 0.15f ) y = 0;
		restX += x * fabs( x ) * speed;
		restY += y * fabs( y ) * speed;
		if ( (int)restX || (int)restY ) {
			Com_QueueEvent( now, SE_MOUSE, (int)restX, (int)restY, 0, NULL );
			restX -= (int)restX;
			restY -= (int)restY;
			nxMenuByPad = qfalse;   // the pointer moved: A clicks under it again
		}
		return;
	}

	if ( !in_gyro->integer || catcher || clc.state != CA_ACTIVE ) {
		restX = restY = 0;
		return;
	}

	{
		float yaw, pitch, roll, sens, myaw, mpitch, dx, dy;
		if ( !nxhal_read_gyro( &yaw, &pitch, &roll ) )
			return;
		if ( fabs( yaw ) < 1.0f ) yaw = 0;       // degrees per second: below that it is the hand's tremor
		if ( fabs( pitch ) < 1.0f ) pitch = 0;
		sens = Cvar_VariableValue( "sensitivity" );
		myaw = Cvar_VariableValue( "m_yaw" );
		mpitch = Cvar_VariableValue( "m_pitch" );
		if ( sens <= 0.0f ) sens = 1.0f;
		if ( myaw == 0.0f ) myaw = 0.022f;
		if ( mpitch == 0.0f ) mpitch = 0.022f;
		// The view turns m_yaw * sensitivity degrees per mouse count: counts = degrees / (m_yaw * sensitivity).
		// Turning the controller left (positive yaw) turns the view left, tilting it up looks up.
		dx = -yaw * dt * in_gyroScale->value / ( fabs( myaw ) * sens );
		dy = -pitch * dt * in_gyroScale->value / ( fabs( mpitch ) * sens );
		if ( in_gyroInvertX->integer ) dx = -dx;
		if ( in_gyroInvertY->integer ) dy = -dy;
		restX += dx;
		restY += dy;
		if ( (int)restX || (int)restY ) {
			Com_QueueEvent( now, SE_MOUSE, (int)restX, (int)restY, 0, NULL );
			restX -= (int)restX;
			restY -= (int)restY;
		}
	}
}

/*
=================
NX_TextFieldKeyboard

The on-screen keyboard while a menu's text field is being edited (a save's name, the player's name): the menus set
ui_nxEditing while they edit one (OUNZE editkbd in ui_shared.c). OK sends the text and Enter, which ends the editing;
cancel sends Escape.
=================
*/
static void NX_TextFieldKeyboard( void )
{
	static qboolean shown;
	qboolean want;
	if ( !( Key_GetCatcher() & KEYCATCH_UI ) ) {
		if ( Cvar_VariableIntegerValue( "ui_nxEditing" ) )
			Cvar_Set( "ui_nxEditing", "0" );   // the menus closed while a field was being edited
		want = qfalse;
	} else {
		want = Cvar_VariableIntegerValue( "ui_nxEditing" ) ? qtrue : qfalse;
	}
	if ( want && !shown ) {
		if ( !SDL_IsTextInputActive() )
			SDL_StartTextInput();
	} else if ( !want && shown ) {
		if ( SDL_IsTextInputActive() && !( Key_GetCatcher() & KEYCATCH_CONSOLE ) )
			SDL_StopTextInput();
	}
	shown = want;
}

/*
=================
Sys_SwitchInputFrame

From IN_Frame, after the controller has been read.
=================
*/
void Sys_SwitchInputFrame( void )
{
	NX_GyroAndPointer();
	NX_TextFieldKeyboard();
}

/*
=================
nxsys_leave

From Sys_PlatformExit, the last step of Sys_Exit before exit().
=================
*/
void nxsys_leave( void )
{
	nxhal_leave( 0 );
	nxhal_exit();
}

// The controller layout written on the first start (ounze_pad.cfg in main/, executed once: the game then keeps the
// bindings in wolfconfig.cfg, and the menu's controls page can change them).
static const char padConfig[] =
	"// ounze-rtcw: controller layout for the first start (Switch button names in comments)\n"
	"set in_joystickUseAnalog 1\n"
	"set in_joystickThreshold 0.15\n"
	"bind PAD0_LEFTSTICK_UP \"+forward\"\n"
	"bind PAD0_LEFTSTICK_DOWN \"+back\"\n"
	"bind PAD0_LEFTSTICK_LEFT \"+moveleft\"\n"
	"bind PAD0_LEFTSTICK_RIGHT \"+moveright\"\n"
	"bind PAD0_RIGHTSTICK_LEFT \"+left\"\n"
	"bind PAD0_RIGHTSTICK_RIGHT \"+right\"\n"
	"bind PAD0_RIGHTSTICK_UP \"+lookup\"\n"
	"bind PAD0_RIGHTSTICK_DOWN \"+lookdown\"\n"
	"bind PAD0_RIGHTTRIGGER \"+attack\"        // ZR\n"
	"bind PAD0_LEFTTRIGGER \"weapalt\"         // ZL: alternate fire, scope\n"
	"bind PAD0_RIGHTSHOULDER \"weapnext\"      // R\n"
	"bind PAD0_LEFTSHOULDER \"weapprev\"       // L\n"
	"bind PAD0_B \"+moveup\"                   // B: jump\n"
	"bind PAD0_A \"+activate\"                 // A: use\n"
	"bind PAD0_Y \"+reload\"                   // Y\n"
	"bind PAD0_X \"+kick\"                     // X\n"
	"bind PAD0_LEFTSTICK_CLICK \"+sprint\"     // left stick press\n"
	"bind PAD0_RIGHTSTICK_CLICK \"+movedown\"  // right stick press: crouch\n"
	"bind PAD0_DPAD_UP \"+zoom\"               // binoculars\n"
	"bind PAD0_DPAD_DOWN \"+useitem\"\n"
	"bind PAD0_DPAD_LEFT \"itemprev\"\n"
	"bind PAD0_DPAD_RIGHT \"itemnext\"\n"
	"bind PAD0_BACK \"notebook\"               // -\n";

static qboolean NX_FileExists( const char *path )
{
	FILE *f = fopen( path, "rb" );
	if ( f ) fclose( f );
	return f != NULL;
}

int main( int argc, char **argv )
{
	nx_launch_opts o;
	static char *args[ 96 ];
	static char store[ 80 ][ 96 ];
	int n = 0, s = 0, rc;
	static const int widths[3] = { 1920, 1600, 1280 }, heights[3] = { 1080, 900, 720 };
	static const int fps[3] = { 60, 40, 30 };
	const char *gamedir;
	qboolean firstStart;

	nxlauncher_load( &o );
	nxhal_init( o.log );
	nxi18n_set( o.lang );
	nxhal_trace_heap( "Start" );

	if ( !nxlauncher_run( &o ) ) {
		nxhal_trace( "Exit: from the launcher" );
		nxhal_leave( 0 );
		nxhal_exit();
		return 0;
	}

	gamedir = o.game[0] ? o.game : BASEGAME;
	firstStart = !NX_FileExists( va( "%s%s/%s", NX_ROOT, gamedir, Q3CONFIG_CFG ) );
	if ( !NX_FileExists( NX_ROOT "main/ounze_pad.cfg" ) ) {
		FILE *f = fopen( NX_ROOT "main/ounze_pad.cfg", "w" );
		if ( f ) {
			fputs( padConfig, f );
			fclose( f );
		}
	}

	nxhal_set_video_mode( 0, o.fps );

#define ARG( ... ) do { snprintf( store[s], sizeof( store[s] ), __VA_ARGS__ ); args[n++] = store[s++]; } while ( 0 )
	args[n++] = (char *)( argc > 0 && argv[0] ? argv[0] : NX_ROOT "rtcw.nro" );
	ARG( "+set" ); ARG( "fs_basepath" ); ARG( "%s", NX_ROOT_NOSLASH );
	ARG( "+set" ); ARG( "fs_homepath" ); ARG( "%s", NX_ROOT_NOSLASH );
	if ( o.game[0] ) { ARG( "+set" ); ARG( "fs_game" ); ARG( "%s", o.game ); }
	ARG( "+set" ); ARG( "in_joystick" ); ARG( "1" );
	ARG( "+set" ); ARG( "r_fullscreen" ); ARG( "0" );
	ARG( "+set" ); ARG( "r_mode" ); ARG( "-1" );
	ARG( "+set" ); ARG( "r_customwidth" ); ARG( "%d", widths[o.res] );
	ARG( "+set" ); ARG( "r_customheight" ); ARG( "%d", heights[o.res] );
	ARG( "+set" ); ARG( "com_maxfps" ); ARG( "%d", fps[o.fps] );
	// 60 and 30 fps: vertical sync (the window presents at 60 Hz). 40 fps: no swap interval, the window's own pacing
	// (nx_hal.c, 40 at 120 Hz) does it, and a swap interval would withdraw the 120 Hz request.
	ARG( "+set" ); ARG( "r_swapInterval" ); ARG( "%d", o.fps == 1 ? 0 : 1 );
	ARG( "+set" ); ARG( "in_gyro" ); ARG( "%d", o.gyro );
	ARG( "+set" ); ARG( "in_gyroScale" ); ARG( "%d.%d", o.gyro_sens / 10, o.gyro_sens % 10 );
	ARG( "+set" ); ARG( "in_gyroInvertY" ); ARG( "%d", o.gyro_invert );
	// The right stick turns j_yaw / j_pitch per unit of tilt; the launcher's sensitivity scales the port's defaults.
	ARG( "+set" ); ARG( "j_yaw" ); ARG( "%.4f", -0.010f * o.stick_sens / 10.0f );
	ARG( "+set" ); ARG( "j_pitch" ); ARG( "%.4f", 0.008f * o.stick_sens / 10.0f );
	if ( o.log >= 2 ) { ARG( "+set" ); ARG( "developer" ); ARG( "1" ); }
	if ( nxhal_test_switch( "no-sound.txt" ) ) { ARG( "+set" ); ARG( "s_initsound" ); ARG( "0" ); }
	if ( firstStart ) { ARG( "+exec" ); ARG( "ounze_pad.cfg" ); }
#undef ARG
	args[n] = NULL;

	nxhal_log( "Starting the engine:" );
	for ( rc = 1; rc < n; rc++ )
		nxhal_log( " %s", args[rc] );
	nxhal_log( "\n" );

	rc = Sys_EngineMain( n, args );   // returns only if Com_Init fails before the main loop
	nxhal_leave( rc );
	nxhal_exit();
	return rc;
}

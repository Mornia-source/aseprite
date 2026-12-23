// Aseprite (private fork)
// Copyright (C) 2026 MorniaOwO
//
// This program is distributed under the terms of
// the End-User License Agreement for Aseprite.
//
// MODS: run through Steam so Steam counts play time. See
// docs/MODDING_NOTES.md section 42.

#ifndef APP_MODS_STEAM_STEAM_RELAUNCH_H_INCLUDED
#define APP_MODS_STEAM_STEAM_RELAUNCH_H_INCLUDED
#pragma once

namespace app { namespace mods {

// Looks for the Steam copy of Aseprite on this machine. If there is one, makes
// sure its Aseprite.exe is our launcher stub (keeping the official exe as
// Aseprite.exe.orig) and points the stub at this executable. Then, only if
// Steam is already running, asks it to start it with the same command line.
// Steam is never launched just for this.
//
// Returns true when Steam was asked to take over: the caller must exit at
// once. Returns false in every other case (no Steam copy, Steam not
// running, not a packaged build, already started by Steam, opted out, any failure), and the program
// just runs normally.
//
// Opt out with an empty file "no-steam.txt" next to the executable, or the
// environment variable ASEPRITE_MODS_NO_STEAM.
bool steam_relaunch_if_needed();

}} // namespace app::mods

#endif

#pragma once
enum:int
{
	SSIG_Invalid = 0xFFFFFFFF,
	SSIG_AudioPlayOnce = 0x00000000,
	SSIG_AudioStop,
	SSIG_AudioPause,
	SSIG_AudioStart,
	SSIG_ColliderAdded,
	SSIG_RenderSystemAdded,
	SSIG_RenderSystemRemoved,
};
// HORIZON – Islands of Tomorrow
#pragma once

#include "CoreMinimal.h"
#include "HorizonPersistence/SaveContainer.h"

class USaveGame;

/**
 * USaveGame <-> container payload (tagged UE serialization + Oodle when it pays off).
 * Shared by UHorizonSaveSubsystem and the automation tests.
 */
namespace HorizonSaveCodec
{
	/** Fills Doc.Payload, Header.Flags and Header.RawPayloadSize. */
	bool Encode(USaveGame* Object, horizon::persistence::SaveDocument& Doc);

	/** Returns nullptr on decompression or deserialization failure. */
	USaveGame* Decode(const horizon::persistence::SaveDocument& Doc);

	/** UE path → std::filesystem::path (UTF-16, so non-ASCII user folders work). */
	std::filesystem::path ToStdPath(const FString& Path);
}

#pragma once

#include "CoreMinimal.h"
#include "UObject/UObjectGlobals.h"

namespace GeneratedAssets
{
// Loads something made by Content/Python/carassets.py; null when it was not run yet.
template <class T>
T* Load(const TCHAR* Folder, const TCHAR* Name)
{
	const FString Path = FString::Printf(TEXT("/Game/Generated/%s/%s.%s"), Folder, Name, Name);
	return LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
}
}

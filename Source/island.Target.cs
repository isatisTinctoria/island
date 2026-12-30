// 版权所有 Epic Games, Inc. 保留所有权利。

using UnrealBuildTool;
using System.Collections.Generic;

public class islandTarget : TargetRules
{
	public islandTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("island");
	}
}

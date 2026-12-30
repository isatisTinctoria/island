// 版权所有 Epic Games, Inc. 保留所有权利。

using UnrealBuildTool;

public class island : ModuleRules
{
	public island(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "Slate", "SlateCore", "Niagara" });

		PrivateDependencyModuleNames.AddRange(new string[] { "AIModule" });
        if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "Kismet", "KismetCompiler", "BlueprintGraph", "AssetRegistry", "MaterialEditor", "UMGEditor", "AudioEditor", "InputBlueprintNodes", "Foliage" });

		// 如使用 Slate UI，请取消下方注释。
		// 可选依赖（取消注释启用）：PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "Niagara" });
		
		// 如使用在线功能，请取消下方注释。
		// 可选依赖（取消注释启用）：PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// 如需包含 OnlineSubsystemSteam，请在 uproject 文件的插件配置中添加它并将 Enabled 设为 true。
	}
}





using UnrealBuildTool;

public class Horizon : ModuleRules
{
	public Horizon(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		PublicIncludePaths.Add(ModuleDirectory);
		bEnableExceptions = true; // HorizonPersistence exposes <filesystem> types; only error_code overloads are used.

		PublicDependencyModuleNames.AddRange(new[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayTags",
			"NetCore", "CoreOnline", "DeveloperSettings", "ProceduralMeshComponent", "HorizonPersistence"
		});

		PrivateDependencyModuleNames.AddRange(new[]
		{
			"Slate", "SlateCore", "ApplicationCore", "EngineSettings", "Sockets", "OnlineSubsystem", "OnlineSubsystemUtils"
		});
	}
}

using UnrealBuildTool;

// Engine-independent persistence core (pure C++20). Also built by Tests/CMakeLists.txt.
public class HorizonPersistence : ModuleRules
{
	public HorizonPersistence(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.NoPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		bEnableExceptions = true; // std::filesystem headers; the code itself only uses error_code overloads.
		PublicDependencyModuleNames.Add("Core");
	}
}

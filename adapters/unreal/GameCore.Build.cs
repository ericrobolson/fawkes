using UnrealBuildTool;
public class GameCore : ModuleRules
{
    public GameCore(ReadOnlyTargetRules Target) : base(Target)
    {
        Type = ModuleType.CPlusPlus;
        CppStandard = CppStandardVersion.Cpp20;
        PCHUsage = PCHUsageMode.NoPCHs;
        bUseUnity = false;
        bEnableExceptions = false;
        bUseRTTI = false;
        PrivateDependencyModuleNames.Add("Core");
    }
}

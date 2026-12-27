using UnrealBuildTool;
public class Denmark : ModuleRules
{
	public Denmark(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ChaosVehicles", "PhysicsCore", "ProceduralMeshComponent", "MeshDescription", "StaticMeshDescription", "Json", "HTTP", "AudioMixer", "Sockets", "Networking", "Slate", "SlateCore", "RHI", "RenderCore" });
	}
}

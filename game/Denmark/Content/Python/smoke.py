import unreal
unreal.log("DKSMOKE engine " + unreal.SystemLibrary.get_engine_version())
unreal.log("DKSMOKE geometryscript " + str(hasattr(unreal, "GeometryScript_MeshEdits")))
unreal.log("DKSMOKE vehicles " + str(hasattr(unreal, "ChaosWheeledVehicleMovementComponent")))

import unreal
m=unreal.load_asset("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst"); ME=unreal.MaterialEditingLibrary
for n in ME.get_scalar_parameter_names(m): unreal.log_warning("DK cloud %s = %.4f"%(n,ME.get_material_instance_scalar_parameter_value(m,n)))
for n in ME.get_vector_parameter_names(m): unreal.log_warning("DK cloud vec %s = %s"%(n,ME.get_material_instance_vector_parameter_value(m,n)))

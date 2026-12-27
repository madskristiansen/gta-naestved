import unreal
for n in ("Body","Glass","Wheel"):
    s=unreal.load_asset("/Game/Vehicles/CLA/Import/cla/StaticMeshes/CLA_"+n); b=s.get_bounds(); unreal.log_warning("DK cla %s origin %s half %s nanite %s %s"%(n,b.origin,b.box_extent,s.get_editor_property("nanite_settings").enabled,[(str(x.material_slot_name),x.material_interface.get_path_name().split(".")[-1]) for x in s.static_materials]))

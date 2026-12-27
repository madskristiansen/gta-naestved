import unreal
m=unreal.load_asset('/Game/Vehicles/SportsCar/SKM_SportsCar'); sk=m.get_editor_property('skeleton'); unreal.log_warning('DK skel %s'%sk.get_path_name())
c=unreal.SkeletalMeshComponent(); c.set_skeletal_mesh_asset(m)
for i in range(c.get_num_bones()):
    b=c.get_bone_name(i); unreal.log_warning('DK bone %s parent %s'%(b,c.get_parent_bone(b)))
for n in ('SM_SportsCar','SM_SportsCar_Wheel','SM_SportsCar_Glass'):
    s=unreal.load_asset('/Game/Vehicles/SportsCar/'+n); b=s.get_bounds(); unreal.log_warning('DK %s origin %s ext %s mats %s'%(n,b.origin,b.box_extent,[str(x.material_slot_name) for x in s.static_materials]))
for p in ('/Game/Vehicles/SportsCar/ABP_SportsCar','/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed','/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple'): unreal.log_warning('DK load %s %s'%(p,unreal.load_asset(p) is not None))

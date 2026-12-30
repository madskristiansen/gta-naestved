# keeps a copy of the cars' bodywork in memory, so that it can be dented (DkDent.cpp)
import unreal
EL = unreal.EditorAssetLibrary; n = 0
for d in ("/Game/Vehicles/CLA/Import", "/Game/Vehicles/Pack/Import", "/Game/Vehicles/SportsCar", "/Game/Craft/Import/craft/StaticMeshes"):
    for a in EL.list_assets(d, True):
        s = unreal.load_asset(a)
        if not isinstance(s, unreal.StaticMesh) or "Wheel" in s.get_name() or ("/Craft/" in a and s.get_name() != "DK_Van"): continue
        s.set_editor_property("allow_cpu_access", True); ns = s.get_editor_property("nanite_settings")
        if ns.enabled: ns.fallback_target = unreal.NaniteFallbackTarget.PERCENT_TRIANGLES; ns.fallback_percent_triangles = .3 if "Body" in s.get_name() else 1.0; ns.fallback_relative_error = 0.0; s.set_editor_property("nanite_settings", ns)
        EL.save_loaded_asset(s, False); n += 1; unreal.log_warning("DK dents %s nanite %s tris %d sections %d" % (s.get_name(), ns.enabled, s.get_num_triangles(0), s.get_num_sections(0)))
unreal.log_warning("DK dents: %d models" % n)

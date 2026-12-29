# Values the cleanup has to keep. Prints them.
import unreal
def show(path, names):
    c = unreal.load_object(None, path)
    d = unreal.get_default_object(c)
    for n in names:
        try: unreal.log('[night] %s.%s = %s' % (path.split('.')[-1], n, d.get_editor_property(n)))
        except Exception as e: unreal.log('[night] %s.%s ? %s' % (path.split('.')[-1], n, str(e)[:120]))
show('/Game/Blueprints/GameMode/BP_TowerFloorGameMode.BP_TowerFloorGameMode_C', ['exploration_music','battle_music','exploration_character_class','exploration_player_controller_class','player_controller_class','default_pawn_class','hud_class','default_party','default_party_members'])
for n in ('BP_ThirdPersonCharacter',):
    c = unreal.load_object(None, '/Game/ThirdPerson/Blueprints/%s.%s_C' % (n, n)); d = unreal.get_default_object(c)
    s = d.get_component_by_class(unreal.UnitStatsComponent)
    if s:
        for p in ('attributes','level','definition','experience'):
            try: unreal.log('[night] stats.%s = %s' % (p, s.get_editor_property(p)))
            except Exception as e: unreal.log('[night] stats.%s ? %s' % (p, str(e)[:100]))
AR = unreal.AssetRegistryHelpers.get_asset_registry(); AR.search_all_assets(True)
for a in AR.get_assets_by_path('/Game', True):
    if str(a.asset_class_path.asset_name) in ('ItemDefinition','DialogueData'):
        o = a.get_asset(); t = str(a.package_name)
        if str(a.asset_class_path.asset_name) == 'ItemDefinition':
            unreal.log('[night] ITEM %s %s' % (t, ' '.join('%s=%s' % (p, o.get_editor_property(p)) for p in ('category','equipment_slot','stat_modifiers','allowed_classes','weight_per_unit'))))
            for p in ('use_effects','use_type','status_effect','can_use_outside_combat'):
                try: unreal.log('[night]    %s=%s' % (p, o.get_editor_property(p)))
                except Exception: pass
unreal.log('[night] DONE')

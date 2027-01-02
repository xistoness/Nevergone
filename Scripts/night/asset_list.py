# The project's own assets the night uses, one entry each. To add one: add an
# entry, run import_assets.py and then build_assets.py.
#
#   folder    under Asset Production/3D Assets
#   textures  the set's name: T_<name>_BC, _N and _ORM become one material
#   meshes    what comes in, without SM_. The code asks for them by this name:
#             Config->Mesh("Shotgun_Pump")
#   glow      optional: the meshes that shine, each with the linear colour of
#             its light and how strong. Each gets its own instance of M_Prop.
#   surface   optional: the folder of the textures, when they are not the meshes'
#   plain     optional: the meshes that are not Nanite, which smears the texture
#             of a triangle as big as a wall
#   solid     optional: the meshes bodies bump into, each with the plain shape
#             that wraps it (BOX or CAPSULE). The rest have none.
ASSETS = [
    dict(folder='Environment/Structures/Barricade', textures='Barricade',
         meshes=['Barricade_Board_A', 'Barricade_Board_B', 'Barricade_Board_C', 'Barricade_Board_D',
                 'Barricade_Stub_A', 'Barricade_Stub_B', 'Barricade_Stake', 'Barricade_Sheet']),
    dict(folder='Items/Weapons/Shotgun', textures='Shotgun',
         meshes=['Shotgun', 'Shotgun_Pump', 'Shotgun_Shell']),
    dict(folder='Items/Weapons/Pistol', textures='Pistol',
         meshes=['Pistol', 'Pistol_Slide', 'Pistol_Magazine', 'Pistol_Casing']),
    dict(folder='Items/Weapons/Rifle', textures='Rifle',
         meshes=['Rifle', 'Rifle_Bolt', 'Rifle_Casing']),
    dict(folder='Items/Weapons/SMG', textures='SMG',
         meshes=['SMG', 'SMG_Bolt', 'SMG_Magazine']),
    dict(folder='Items/Weapons/Turret', textures='Turret',
         meshes=['Turret_Base', 'Turret_Yoke', 'Turret_Gun', 'Turret_Barrel', 'Turret_Casing']),
    dict(folder='Environment/Structures/StakeTrap', textures='StakeTrap',
         meshes=['Trap_Frame', 'Trap_Stake_A', 'Trap_Stake_B', 'Trap_Stake_C',
                 'Trap_Stake_A_Used', 'Trap_Stake_B_Used', 'Trap_Stake_C_Used']),
    dict(folder='Environment/Structures/Charge', textures='Charge',
         meshes=['Charge_Drum', 'Charge_Pack', 'Charge_Husk', 'Charge_Lid', 'Charge_Detonator', 'Charge_Lever', 'Charge_Lamp']),
    dict(folder='Environment/Structures/Depot', textures='Depot',
         meshes=['Depot_Bench', 'Depot_ShellBox', 'Depot_ShellBox_Open', 'Depot_Plank_A', 'Depot_Plank_B']),
    dict(folder='Environment/Doors/SteelDoor', textures='Door',
         meshes=['Door_Frame', 'Door_Leaf', 'Door_Roller', 'Door_Bar']),
    dict(folder='Items/Weapons/Crowbar', textures='Crowbar', meshes=['Crowbar']),
    dict(folder='Environment/Structures/Perimeter', textures='Perimeter',
         meshes=['Perimeter_A', 'Perimeter_B', 'Perimeter_Half', 'Perimeter_Post', 'RoadBarrier', 'Rubble'],
         solid={'RoadBarrier': 'BOX'}),
    dict(folder='Environment/Props/Yard', textures='Yard',
         meshes=['Yard_Pallet', 'Yard_Tyre', 'Yard_Spool', 'Yard_Cylinder', 'Yard_Crate', 'Yard_Crate_Lid', 'Yard_Bin', 'Yard_Bin_Lid', 'Yard_Bag'],
         solid={'Yard_Pallet': 'BOX', 'Yard_Tyre': 'BOX', 'Yard_Spool': 'BOX', 'Yard_Cylinder': 'CAPSULE', 'Yard_Crate': 'BOX', 'Yard_Bin': 'BOX'}),
    dict(folder='Environment/Lights', textures='Lights',
         meshes=['Flood_Arm', 'Flood_Head', 'Flood_Lens', 'PostLamp', 'PostLamp_Tubes', 'Pendant', 'Pendant_Bulb'],
         glow={'Flood_Lens': ((1.0, .905, .807), 0.4),       # the floods, a neutral white: build_map.py
               'PostLamp_Tubes': ((1.0, .42, .10), 0.6),    # the posts: ANightPost
               'Pendant_Bulb': ((1.0, .39, .08), 0.8)}),    # the ceiling: build_map.py
    # The cycle's shelter. Placed by Scripts/cycle/build_assets.py, which also
    # makes the glass and the water see-through.
    dict(folder='Environment/Props/Shelter', textures='Shelter',
         meshes=['TaskBoard'] + ['TaskBoard_Tag%d' % i for i in range(1, 7)] + ['ResearchBench', 'Research_Glassware', 'Research_Vial'],
         solid={'TaskBoard': 'BOX', 'ResearchBench': 'BOX'}),
    dict(folder='Environment/Props/Camp', textures='Camp',
         meshes=['Workbench', 'BarrelStove', 'BarrelStove_Embers', 'RainBarrel', 'RainBarrel_Water', 'Cot', 'Lantern', 'Lantern_Glass'],
         glow={'BarrelStove_Embers': ((1.0, .30, .05), 2.0),
               'Lantern_Glass': ((1.0, .55, .20), 1.2)},
         solid={'Workbench': 'BOX', 'BarrelStove': 'BOX', 'RainBarrel': 'CAPSULE', 'Cot': 'BOX'}),
    # What the shelter is furnished and clad with. The building kit brings the
    # same files on its own: it comes after the night.
    dict(folder='Environment/Props/Living', textures='Living', meshes=['Sofa', 'DiningTable'],
         solid={'Sofa': 'BOX', 'DiningTable': 'BOX'}),
    dict(folder='Environment/Props/Knockables', textures='Knockables', meshes=['WoodChair'], solid={'WoodChair': 'BOX'}),
    dict(folder='Environment/Props/Industry', textures='Industry', meshes=['Tank'], solid={'Tank': 'BOX'}),
    dict(folder='Items/Supplies', textures='Supplies', meshes=['Supply_Fuel']),
    dict(folder='Environment/Building', surface='Environment/Surfaces', textures='Corrugated', meshes=['Wall_300'], plain=['Wall_300']),
]

ROOT = '/Game/Night/Props'

def mesh_path(entry, name):
    return '%s/%s/SM_%s' % (ROOT, entry['textures'], name)

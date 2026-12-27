# The project's own assets the night uses, one entry each. To add one: add an
# entry, run import_assets.py and then build_assets.py.
#
#   folder    under Asset Production/3D Assets
#   textures  the set's name: T_<name>_BC, _N and _ORM become one material
#   meshes    what comes in, without SM_. The code asks for them by this name:
#             Config->Mesh("Shotgun_Pump")
ASSETS = [
    dict(folder='Environment/Structures/Barricade', textures='Barricade',
         meshes=['Barricade_Board_A', 'Barricade_Board_B', 'Barricade_Board_C', 'Barricade_Board_D',
                 'Barricade_Stub_A', 'Barricade_Stub_B', 'Barricade_Stake', 'Barricade_Sheet']),
    dict(folder='Items/Weapons/Shotgun', textures='Shotgun',
         meshes=['Shotgun', 'Shotgun_Pump', 'Shotgun_Shell']),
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
]

ROOT = '/Game/Night/Props'

def mesh_path(entry, name):
    return '%s/%s/SM_%s' % (ROOT, entry['textures'], name)

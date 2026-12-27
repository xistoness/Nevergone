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
]

ROOT = '/Game/Night/Props'

def mesh_path(entry, name):
    return '%s/%s/SM_%s' % (ROOT, entry['textures'], name)

# What the building kit brings from Asset Production/3D Assets, one entry per
# folder. Read by import_kit.py. No engine here: check_plan.py reads it too.
#
#   SURFACES   the repeating textures, one material each
#   BUILDING   the kit itself: every piece takes surfaces and brings its UCX_ in
#              the file. By the start of the name, what each slot wears; a piece
#              with more slots repeats the last
#   PROPS      whole folders: every SM_*.fbx in them, one material per folder
#   SOLID      the plain shape of what bodies bump into, where the manual asks
#              for one: BOX (the whole piece) or a list of boxes, each
#              (x0, x1, y0, y1, z0, z1). What is not here has no collision.
ROOT = '/Game/Cycle/BuildingKit'
PROPS_ROOT = ROOT + '/Props'

SURFACES = ['Asphalt', 'Brick', 'Ceiling', 'Concrete', 'Corrugated', 'FloorTile', 'FloorWood', 'Institution', 'Linoleum', 'Metal', 'Plaster', 'RoofTile', 'Rubble', 'Siding', 'Wallpaper', 'WallTile']

WALL = ('Brick', 'Plaster', 'Brick')
SLAB = ('FloorTile', 'Ceiling', 'Concrete')
KIT = 'Environment/Building'
# The longest start that fits wins.
BUILDING = {
    'Wall_': WALL, 'Wall_Post': ('Plaster',), 'Gable_': WALL, 'Parapet_': ('Brick', 'Plaster', 'Concrete'),
    'Floor_': SLAB, 'Floor_Broken': SLAB + ('Metal',), 'Ceiling_': ('Ceiling',), 'Ceiling_Broken': ('Ceiling', 'Metal'),
    'Stairs': ('Concrete',), 'Column': ('Concrete',), 'Beam_': ('Concrete',), 'Canopy_': ('Concrete',), 'Band_': ('Concrete',),
    'Skirting_': ('FloorWood',), 'Rail_': ('Metal',), 'SignBoard': ('Metal',),
    'Planter_': ('Brick', 'Concrete', 'Rubble', 'FloorWood'),
    'Roof_300': ('RoofTile', 'Ceiling', 'Concrete'), 'Roof_Eave': ('Metal',), 'Roof_Ridge': ('RoofTile',), 'Collapse_300': ('Concrete', 'Rubble'), 'Rubble_Low': ('Concrete', 'Ceiling', 'Metal')}
def wear_of(piece, slots):
    wear = BUILDING[max((k for k in BUILDING if piece.startswith(k)), key=len)]
    return [wear[min(i, len(wear) - 1)] for i in range(slots)]
# What the kit has no collision for, by its manual.
BARE = ('Skirting_', 'Ceiling_', 'Roof_Ridge', 'Rubble_Low')

PROPS = ['Environment/Doors/RoomDoors', 'Environment/Doors/Openings', 'Environment/Devices/Generator', 'Environment/Devices/Radio', 'Items/HandItems', 'Items/Supplies'] + ['Environment/Props/' + n for n in (
    'Kitchen', 'Storage', 'Office', 'Shop', 'Clinic', 'Industry', 'Yard', 'Street', 'Living', 'Knockables',
    'Bedroom', 'Bathroom', 'Police', 'Garage', 'Lab', 'Warehouse')] + ['Vehicles/Sedan', 'Environment/Structures/Fences']

DECALS = ['Arrow', 'Bullets', 'Crack', 'CrackCorner', 'CrackLong', 'Cross', 'Damp', 'Drop', 'Eye', 'House', 'Leaves', 'Oil', 'Peel', 'Rust', 'Shatter', 'Soot', 'Tyre']

# The kinds of material, by the end of the mesh's name (3D Assets/MANUAL.md).
SEE_THROUGH = ('_Glass', '_GlassBroken', '_Water', '_Bottle')
OPAQUE = ('Throw_Bottle',)
WIRE = ('_Mesh', '_MeshTorn')
# How bright. Nothing here lights the room: that is a light's work.
SHINES = {'Monitor_Screen': 0.0, 'TV_Screen': 0.0, 'ControlDesk_Lamps': 0.6, 'Vending_Glow': 0.8, 'Cooler_Glow': 0.8, 'StreetLamp_Lens': 0.8, 'FloorLamp_Shade': 0.5, 'Generator_Lamp': 1.0, 'Radio_Dial': 0.8, 'Flashlight_Lens': 1.0}

BOX = 'BOX'
# How tall the shape of low furniture is, taller than the piece: at the 42 to 56
# it has, the navmesh would go over it, and a body does not.
LOW = 60
SOLID = {n: BOX for n in '''
    RoomDoor_Planks Window_Planks
    Fridge Stove Counter CounterSink WallCupboard MedCabinet
    Locker FileCabinet MetalShelf Toolbox
    OfficeChair Monitor Computer Bookcase Copier WaterCooler
    Gondola ShopCounter Till Vending Cooler FuelPump
    ClinicBed IVStand Wheelchair MedTrolley PrivacyScreen FirstAid
    Pipe_Straight Pipe_Half Pipe_Elbow Pipe_Tee Pipe_Valve ControlDesk Tank Ladder StepLadder HandTruck
    Yard_Pallet Yard_Tyre Yard_Spool Yard_Cylinder Yard_Bin
    Hydrant SignPost ShoppingCart PowerBox
    TV WoodChair PlantPot CanStack Can TrafficCone MopBucket
    Wardrobe Dresser Toilet Basin Washer
    Cell_150 Cell_300 Cell_Post Cell_Door GunLocker EvidenceRack FrontDesk_Gate CellBunk
    ToolCart Compressor Engine TyreRack
    SchoolDesk Blackboard LabBench LabStool Centrifuge SampleFreezer
    Rack_Beams CardBox_A CardBox_B CardBox_Open BoxPallet
    SlatScreen Fence_Post Fence_Gate Fence_300_Mesh Fence_150_Mesh
    ShopWindow_Planks Window_Bars Shutter Shutter_Bent
    Generator Radio Throw_Bottle Throw_Brick Throw_Clock Throw_Bait
    Supply_Ammo Supply_Medicine Supply_Fuel Supply_Food Supply_Material'''.split()}
# A leaf: ADoor decides when it stops a body. Without the handles.
LEAF = [(-2.5, 2.5, 0, 118, 0, 199)]
SOLID.update({n: LEAF for n in ('RoomDoor_Wood', 'RoomDoor_WoodBroken', 'RoomDoor_Metal', 'RoomDoor_Shop')})
SOLID.update({
    # Whole, it stops a body; broken, it does not.
    'ShopWindow_Glass': [(-2, 2, -124, 124, 5, 205)],
    'Window_Glass': [(-2, 2, -52, 52, 6, 101)],
    'Hatch_Glass': [(-2, 2, -72, 72, 14, 94)],
    # Only the opening it leaves is free: 123 high.
    'Shutter_Half': [(-11, -3, -127, 127, 123, 255)],
    'Desk': [(-36, 36, -71, 70, 70, 76), (-36, 36, -60, -20, 0, 70)],
    'StreetBench': [(-35, 20, -80, 79, 0, LOW), (-35, -20, -80, 79, LOW, 89)],
    'StreetLamp': [(-14, 14, -14, 14, 0, 586)],
    'Dumpster': [(-58, 60, -98, 98, 0, 128)],
    'Sofa': [(-45, 40, -104, 104, 0, LOW), (-45, -15, -104, 104, LOW, 83)],
    'Armchair': [(-45, 40, -45, 45, 0, LOW), (-45, -15, -45, 45, LOW, 83)],
    'CoffeeTable': [(-29, 29, -56, 56, 0, LOW)],
    'DiningTable': [(-42, 42, -75, 74, 68, 75)],
    'FloorLamp': [(-14, 14, -14, 14, 0, 166)],
    'Mop': [(-5, 5, -5, 5, 0, 144)],
    'Bed': [(-108, 107, -84, 84, 0, LOW), (-108, -96, -84, 84, LOW, 111)],
    'Bathtub': [(-39, 39, -89, 85, 0, 14), (-39, -30, -89, 85, 14, 60), (30, 39, -89, 85, 14, 60), (-30, 30, -89, -78, 14, 60), (-30, 30, 76, 85, 14, 60)],
    'Cell_Frame': [(-9, 2, 2, 5, 0, 237), (-9, 2, 101, 198, 0, 237), (-9, 2, 5, 101, 217, 237)],
    'FrontDesk': [(10, 41, -110, 110, 0, 113), (-37, 10, -110, 110, 0, 75)],
    'CarLift': [(-24, 28, -173, -140, 0, 292), (-24, 28, 132, 165, 0, 292), (-24, 28, -140, 132, 275, 292)],
    'EngineHoist': [(-58, 86, -43, 43, 0, 20), (-58, -30, -12, 12, 20, 179)],
    'FumeHood': [(-41, 41, -75, 75, 0, 90), (-41, 41, -75, -66, 90, 232), (-41, 41, 66, 75, 90, 232), (-41, 41, -66, 66, 180, 232), (-41, -30, -66, 66, 90, 180)],
    'Rack_Upright': [(-57, -45, -7, 7, 0, 380), (45, 57, -7, 7, 0, 380)],
    'Forklift': [(-110, 60, -58, 58, 0, 105), (-70, 60, -50, 50, 105, 209)],
    'Sedan_Body': [(-234, 235, -92, 92, 12, 96), (-130, 75, -75, 75, 96, 142)],
    'PalletJack': [(-60, 78, -26, 26, 0, LOW)],
    'TVStand': [(-21, 21, -62, 62, 0, LOW)],
    'Nightstand': [(-19, 20, -23, 23, 0, LOW)],
    'Yard_Crate': [(-44, 44, -32, 32, 0, LOW)],
    'Fence_300_MeshTorn': [(1, 3, 6, 100, 4, 214), (1, 3, 200, 292, 4, 214)],
    'Scaffold': [(-104, 104, -55, 56, 170, 178), (-104, -96, -55, 56, 0, 204), (96, 104, -55, 56, 0, 204)],
})

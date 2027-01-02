# Every weapon of the game, one entry each: build_assets.py makes a
# UWeaponDefinition out of it (WD_<id>, in /Game/Night/Weapons) and puts it on
# DA_Night's list. To add one that works like those there are: its meshes in
# asset_list.py, its sounds in make_sounds.py if it has any, an entry here, and
# run import_assets.py and build_assets.py. No code.
#
#   id        what a saved campaign knows it by: never changed
#   use       'day', 'night' (carried) or 'post' (fixed at one)
#   spec      the numbers of FWeaponSpec that are not its defaults
#   ammo      kind in the depot, how it is called, how much a night opened by
#             itself has, how much the others leave for the player, rounds a box
#             on the bench stands for. Without it, it never runs dry
#   body      its mesh, without SM_; sockets Muzzle and Eject
#   parts     mesh, what moves it (STILL, SLIDE, PUMP, BOLT or MAGAZINE), where it
#             is at the end of the way, and optionally socket and roll
#   grip      pitch, yaw and roll in the right hand, measured on the aiming pose
#             so that there the barrel looks ahead
#   left      optional: where the left wrist goes, and the part it follows
#   anims     hold, aim, fire, reload: names of build_assets.py's list
#   ally      what somebody the player does not drive changes to it for
#   robot     the same for the robot that plays instead of a person
#   pace      share of its rate an ally keeps up
PALM = (-9.0, 3.0, 0.0)

WEAPONS = [
    dict(id='Pistol', name='Pistol', use=('day', 'night'),
         # One to the head is enough for a Common; four to the body.
         spec=dict(damage=34.0, head_multiplier=4.0, brute_multiplier=0.45, hip_spread=2.0, aim_spread=0.4, shots_per_second=4.0, magazine=12,
                   reload_seconds=1.6, recoil=0.6, range=6000.0, falloff_start=3000.0),
         body='Pistol', parts=[('Pistol_Slide', 'SLIDE', (-3.2, 0, 0)), ('Pistol_Magazine', 'MAGAZINE', (-3.38, 0, -12.61))],
         grip=(5.0, 168.0, -3.0), case='Pistol_Casing', eject='SLIDE', hold_rate=0.0, fire_rate=1.6, pace=0.36,
         anims=('HoldPistol', 'AimPistol', 'FirePistol', 'ReloadPistol'), sounds=('PistolFire', 'PistolReload')),
    dict(id='Shotgun', name='Shotgun', use=('night',),
         spec=dict(damage=28.0, pellets=9, head_multiplier=1.6, hip_spread=4.2, aim_spread=2.8, shots_per_second=1.1, magazine=5,
                   reload_seconds=2.8, recoil=2.6, range=2600.0, falloff_start=800.0, push=110.0, max_targets=3, infinite_ammo=False),
         ammo=('Shells', 'Shells', 40, 16, 5),
         body='Shotgun', parts=[('Shotgun_Pump', 'PUMP', (-6.5, 0, 0))],
         grip=(2.0, 159.0, 9.0), case='Shotgun_Shell', eject='PUMP', big_flash=True, fire_rate=1.3,
         anims=('HoldShotgun', 'AimShotgun', 'FireShotgun', 'ReloadShotgun'), sounds=('ShotgunFire', 'ShotgunReload'),
         ally=dict(brute_to=900.0, crowd=4, crowd_range=420.0), robot=dict(brute_to=1300.0, crowd=3, crowd_range=480.0)),
    dict(id='FixedGun', name='Fixed gun', use=('post',),
         spec=dict(damage=30.0, head_multiplier=1.8, hip_spread=1.7, aim_spread=1.2, shots_per_second=9.0, magazine=0, recoil=0.12,
                   falloff_start=4000.0, push=25.0, max_targets=2, automatic=True, infinite_ammo=False),
         case='Turret_Casing', sounds=('TurretFire',)),
]
SIDEARM, FIXED = 'Pistol', 'FixedGun'

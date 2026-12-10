/**
 * @file startrack_az_el_mount.scad
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Parametric 3D-printable NEMA 17 / NEMA 23 dual-axis Az/El tripod rotator fixture.
 * @details Models the complete portable Star Track antenna mount including:
 *          1. Heavy-duty 3/8"-16 (and 1/4"-20 bushing) tripod base adapter with 6808-2RS
 *             azimuth bearing seat, coax/slip-ring central bore, and Az home limit boss.
 *          2. Rotating gusseted U-yoke with configurable NEMA 17 or NEMA 23 elevation drive
 *             faceplate, dual 608-2RS elevation bearing seats, and El 0/90 limit switch bosses.
 *          3. Split VHF/UHF Yagi boom clamp cradle (square or round boom) with integrated
 *             rear counterweight rod socket and coaxial cable strain-relief clip.
 *          4. Base-mounted electronics hub mounting tray for ESP32-S3/RP2040, drivers, & IMU.
 *          Designed for PETG/ASA 3D printing (no supports required on print_plate layout) and
 *          direct mating with the 6 mm 6061-T6 aluminum templates in hardware/plates/.
 */

/* [Render & Preview Controls] */
// Select assembly preview or individual printable parts
render_mode = "assembled"; // ["assembled", "print_plate", "tripod_base", "az_yoke", "boom_clamp", "electronics_tray"]
// Preview azimuth angle in degrees (used in assembled mode)
preview_az_angle = 25; // [0:360]
// Preview elevation angle in degrees (used in assembled mode)
preview_el_angle = 35; // [0:180]
// Mesh resolution ($fn)
$fn = 72;

/* [Actuator Sizing: NEMA 17 vs NEMA 23] */
// Select stepper frame size for both Azimuth and Elevation motor interfaces
motor_size = "NEMA17"; // ["NEMA17", "NEMA23"]

/* [Tripod & Bearing Hardware] */
// Standard camera tripod stud diameter: 9.525 mm (3/8"-16) or 6.35 mm (1/4"-20)
tripod_stud_dia = 9.7;
// Hex pocket across-flats for 3/8"-16 nut / threaded insert (14.4 mm for 3/8"-16 hex)
tripod_nut_af = 14.5;
// Central hollow-bore slip ring / coax rotary joint clearance diameter (mm)
slip_ring_bore_dia = 24.4;
// Azimuth radial bearing OD (6808-2RS = 52.0 mm, add 0.3 mm print clearance)
az_bearing_od = 52.3;
az_bearing_h = 7.4;
// Elevation radial bearing OD (608-2RS = 22.0 mm, add 0.25 mm print clearance)
el_bearing_od = 22.25;
el_bearing_h = 7.3;
// Elevation main shaft diameter (mm)
el_shaft_dia = 8.2;

/* [Yagi Boom & Counterweight Parameters] */
// Antenna boom cross-section profile
boom_shape = "square"; // ["square", "round"]
// Boom outer dimension: 20.0 mm (Arrow/custom) or 25.4 mm (1-inch aluminum tube)
boom_outer_mm = 20.4;
// Counterweight threaded rod diameter (M12 = 12.3 mm or 1/2"-13 = 13.0 mm)
counterweight_rod_dia = 12.4;

/* [Derived Parametric Constants] */
nema_plate_w = (motor_size == "NEMA23") ? 58.0 : 43.0;
nema_bolt_spacing = (motor_size == "NEMA23") ? 47.14 : 31.0;
nema_pilot_dia = (motor_size == "NEMA23") ? 38.4 : 22.4;
nema_screw_dia = (motor_size == "NEMA23") ? 5.3 : 3.4;

wall_t = 8.0;
base_w = 120.0;
base_h = 26.0;
yoke_inner_w = (motor_size == "NEMA23") ? 104.0 : 88.0;
yoke_arm_t = 12.0;
yoke_arm_w = (motor_size == "NEMA23") ? 76.0 : 62.0;
yoke_pivot_z = (motor_size == "NEMA23") ? 115.0 : 96.0;
yoke_base_t = 12.0;

/* ============================================================================
 * UTILITY MODULES
 * ============================================================================ */

module rounded_box_xy(w, d, h, r) {
    hull() {
        for (sx = [-1, 1], sy = [-1, 1]) {
            translate([sx * (w / 2 - r), sy * (d / 2 - r), 0])
                cylinder(h = h, r = r);
        }
    }
}

module hex_pocket(af, h) {
    // Circumradius from across-flats distance
    r_circum = af / (2 * cos(30));
    cylinder(h = h, r = r_circum, $fn = 6);
}

module nema_bolt_pattern(h = 30) {
    // Center pilot bore
    cylinder(h = h, d = nema_pilot_dia, center = true);
    // Four corner mounting holes
    for (sx = [-1, 1], sy = [-1, 1]) {
        translate([sx * nema_bolt_spacing / 2, sy * nema_bolt_spacing / 2, 0])
            cylinder(h = h, d = nema_screw_dia, center = true);
    }
}

module limit_switch_boss(h = 10) {
    // Standard microswitch / Hall sensor bracket (20 mm hole pitch, M3)
    difference() {
        rounded_box_xy(28, 12, h, 3);
        for (sx = [-1, 1]) {
            translate([sx * 10.0, 0, -1])
                cylinder(h = h + 2, d = 3.2);
        }
    }
}

/* ============================================================================
 * COMPONENT 1: TRIPOD BASE ADAPTER & AZIMUTH BEARING HOUSING
 * ============================================================================ */

module tripod_base_housing() {
    difference() {
        union() {
            // Main 120 x 120 mm base plate matching hardware/plates/tripod_base_plate.svg
            rounded_box_xy(base_w, base_w, base_h, 6.0);

            // Raised azimuth bearing collar
            translate([0, 0, base_h - 0.1])
                cylinder(h = az_bearing_h + 3.0, d = az_bearing_od + 16.0);

            // Azimuth 0-deg Home limit-switch boss on +Y edge
            translate([0, az_bearing_od / 2 + 12.0, base_h - 0.1])
                limit_switch_boss(h = 10.0);
        }

        // Central slip-ring / coax rotary joint bore
        translate([0, 0, -1])
            cylinder(h = base_h + az_bearing_h + 6.0, d = slip_ring_bore_dia);

        // Upper 6808-2RS azimuth bearing press-fit pocket
        translate([0, 0, base_h + 3.0 - 0.05])
            cylinder(h = az_bearing_h + 1.0, d = az_bearing_od);

        // Underside 3/8"-16 tripod boss recess (off-center tripod adapter option or spider mount)
        // Plus 4x M5 inner bolt circle (R = 32 mm, 45 deg) for aluminum tripod plate
        for (a = [45, 135, 225, 315]) {
            rotate([0, 0, a])
                translate([32.0, 0, -1])
                    cylinder(h = base_h + 2, d = 5.3);
        }

        // Outer 4x M5 bearing-housing / NEMA mount bolt circle (R = 46 mm)
        for (a = [0, 90, 180, 270]) {
            rotate([0, 0, a])
                translate([46.0, 0, -1])
                    cylinder(h = base_h + 2, d = 5.3);
        }

        // Corner 4x M5 holes (100 x 100 mm) for underside electronics hub enclosure
        for (sx = [-1, 1], sy = [-1, 1]) {
            translate([sx * 50.0, sy * 50.0, -1])
                cylinder(h = base_h + 2, d = 5.3);
        }

        // Azimuth NEMA drive bolt pattern on underside pocket (direct/planetary coaxial drive)
        translate([0, 0, 8.0])
            nema_bolt_pattern(h = 20.0);

        // Recessed 3/8"-16 tripod stud & hex locknut pocket on rear/side tripod bridge block
        translate([0, -46.0, -1]) {
            cylinder(h = 12.0, d = tripod_stud_dia);
            translate([0, 0, 8.0])
                hex_pocket(tripod_nut_af, 10.0);
        }
    }
}

/* ============================================================================
 * COMPONENT 2: ROTATING AZIMUTH U-YOKE WITH ELEVATION MOTOR & BEARING SEATS
 * ============================================================================ */

module yoke_side_arm(is_motor_side = false) {
    arm_h = yoke_pivot_z;
    difference() {
        union() {
            // Main upright column with circular bearing boss at elevation pivot
            hull() {
                translate([-yoke_arm_w / 2, 0, 0])
                    cube([yoke_arm_w, yoke_arm_t, 12.0]);
                translate([0, 0, arm_h])
                    rotate([-90, 0, 0])
                        cylinder(h = yoke_arm_t, d = yoke_arm_w);
            }

            // Triangular reinforcement gusset joining side arm to yoke floor
            hull() {
                translate([-yoke_arm_w / 2 + 8, 0, 0])
                    cube([yoke_arm_w - 16, yoke_arm_t + 14.0, 4.0]);
                translate([-yoke_arm_w / 2 + 8, 0, 32.0])
                    cube([yoke_arm_w - 16, yoke_arm_t, 4.0]);
            }

            // Elevation 0-deg / 90-deg limit switch boss on inner wall
            if (!is_motor_side) {
                translate([0, yoke_arm_t + 5.0, arm_h - 40.0])
                    rotate([90, 0, 0])
                        limit_switch_boss(h = 8.0);
            }
        }

        // Elevation shaft through-bore
        translate([0, -2, arm_h])
            rotate([-90, 0, 0])
                cylinder(h = yoke_arm_t + 20, d = el_shaft_dia + 2.0);

        // 608-2RS radial bearing seat on inner face
        translate([0, yoke_arm_t - el_bearing_h + 0.1, arm_h])
            rotate([-90, 0, 0])
                cylinder(h = el_bearing_h + 2.0, d = el_bearing_od);

        // Elevation NEMA 17 / NEMA 23 motor & gearbox mount holes on motor side
        if (is_motor_side) {
            translate([0, yoke_arm_t / 2, arm_h])
                rotate([90, 0, 0])
                    nema_bolt_pattern(h = yoke_arm_t + 20);
        } else {
            // Weight-reduction lightening slot on idler arm
            hull() {
                translate([0, -2, 38.0])
                    rotate([-90, 0, 0])
                        cylinder(h = yoke_arm_t + 20, d = 20.0);
                translate([0, -2, arm_h - 38.0])
                    rotate([-90, 0, 0])
                        cylinder(h = yoke_arm_t + 20, d = 20.0);
            }
        }
    }
}

module az_yoke_assembly() {
    yoke_total_w = yoke_inner_w + 2 * yoke_arm_t;
    difference() {
        union() {
            // Yoke base bridge plate
            rounded_box_xy(yoke_total_w, yoke_arm_w, yoke_base_t, 6.0);

            // Azimuth hub spigot mating into 6808-2RS inner race (40 mm ID)
            translate([0, 0, -az_bearing_h - 2.0])
                cylinder(h = az_bearing_h + 2.1, d = 39.7);

            // Left arm (Elevation NEMA motor / gearbox side, -X)
            translate([-yoke_total_w / 2, 0, yoke_base_t - 0.1])
                rotate([0, 0, -90])
                    yoke_side_arm(is_motor_side = true);

            // Right arm (Elevation idler bearing & limit switch side, +X)
            translate([yoke_total_w / 2, 0, yoke_base_t - 0.1])
                rotate([0, 0, 90])
                    yoke_side_arm(is_motor_side = false);
        }

        // Central coaxial & slip-ring pass-through bore through azimuth spindle
        translate([0, 0, -az_bearing_h - 4.0])
            cylinder(h = yoke_base_t + az_bearing_h + 8.0, d = slip_ring_bore_dia);

        // 4x M5 coupling flange bolt holes on R = 28 mm for azimuth drive coupler
        for (a = [45, 135, 225, 315]) {
            rotate([0, 0, a])
                translate([28.0, 0, -az_bearing_h - 4.0])
                    cylinder(h = yoke_base_t + az_bearing_h + 8.0, d = 5.3);
        }
    }
}

/* ============================================================================
 * COMPONENT 3: YAGI BOOM CLAMP CRADLE & COUNTERWEIGHT ARM SOCKET
 * ============================================================================ */

module boom_clamp_cradle() {
    cradle_w = yoke_inner_w - 8.0;
    cradle_l = 86.0;
    cradle_h = boom_outer_mm + 20.0;

    difference() {
        union() {
            // Central elevation pivot block
            translate([0, 0, 0])
                rounded_box_xy(cradle_w, cradle_l, cradle_h, 5.0);

            // Rear counterweight threaded-rod boss (-Y end)
            translate([0, -cradle_l / 2 - 18.0, cradle_h / 2])
                rotate([-90, 0, 0])
                    cylinder(h = 24.0, d = counterweight_rod_dia + 12.0);

            // Coax strain-relief clip saddle (+X side)
            translate([cradle_w / 2 - 1.0, -18.0, cradle_h / 2])
                rotate([0, 90, 0])
                    cylinder(h = 10.0, d = 16.0);
        }

        // Horizontal elevation drive shaft bore along X axis
        translate([-cradle_w / 2 - 2, 0, cradle_h / 2 - 8.0])
            rotate([0, 90, 0])
                cylinder(h = cradle_w + 4, d = el_shaft_dia);

        // Twin M4 set-screw / shaft-pin clamping holes into elevation shaft
        for (sx = [-18, 18]) {
            translate([sx, 0, -1])
                cylinder(h = cradle_h / 2, d = 4.2);
        }

        // Yagi antenna boom channel running along Y axis on upper half
        translate([0, 0, cradle_h - boom_outer_mm / 2 - 4.0]) {
            if (boom_shape == "square") {
                cube([boom_outer_mm, cradle_l + 6.0, boom_outer_mm], center = true);
            } else {
                rotate([90, 0, 0])
                    cylinder(h = cradle_l + 6.0, d = boom_outer_mm, center = true);
            }
        }

        // Split-clamp relief slot above boom channel
        translate([0, 0, cradle_h - 2.0])
            cube([boom_outer_mm - 4.0, cradle_l + 6.0, 10.0], center = true);

        // 4x M5 boom-clamping bolt bores + hex nut traps across Yagi boom
        for (sy = [-26.0, 26.0], sx = [-1, 1]) {
            translate([sx * (boom_outer_mm / 2 + 8.5), sy, -1]) {
                cylinder(h = cradle_h + 4, d = 5.3);
                hex_pocket(8.2, 5.0);
            }
        }

        // Counterweight threaded-rod socket bore (M12 / 1/2"-13) + locking M4 cross-bolt
        translate([0, -cradle_l / 2 - 20.0, cradle_h / 2])
            rotate([-90, 0, 0])
                cylinder(h = 28.0, d = counterweight_rod_dia);
        translate([0, -cradle_l / 2 - 10.0, -1])
            cylinder(h = cradle_h + 2, d = 4.2);

        // Coax RG-58 / LMR-240 zip-tie saddle bore (6.5 mm)
        translate([cradle_w / 2 + 4.0, -18.0, cradle_h / 2])
            rotate([90, 0, 0])
                cylinder(h = 22.0, d = 6.5, center = true);
    }
}

/* ============================================================================
 * COMPONENT 4: ENCLOSED ELECTRONICS HUB MOUNT TRAY (ESP32-S3 / RP2040 / IMU)
 * ============================================================================ */

module electronics_hub_tray() {
    tray_w = 116.0;
    tray_d = 116.0;
    tray_h = 34.0;
    wall = 3.5;

    difference() {
        union() {
            rounded_box_xy(tray_w, tray_d, tray_h, 6.0);
        }
        // Hollow electronics bay
        translate([0, 0, wall])
            rounded_box_xy(tray_w - 2 * wall, tray_d - 2 * wall, tray_h, 4.0);

        // Corner 4x M5 mounting holes aligning with tripod_base_housing (100 x 100 mm)
        for (sx = [-1, 1], sy = [-1, 1]) {
            translate([sx * 50.0, sy * 50.0, -1])
                cylinder(h = wall + 2, d = 5.3);
        }

        // USB-C host cable gland cutout (+Y face)
        translate([0, tray_d / 2, 16.0])
            rotate([90, 0, 0])
                cylinder(h = 10.0, d = 14.0, center = true);

        // 12V/24V XT60 / Powerpole cable gland cutout (-Y face)
        translate([0, -tray_d / 2, 16.0])
            rotate([90, 0, 0])
                cylinder(h = 10.0, d = 16.0, center = true);
    }

    // Internal M2.5 standoffs for MCU (50 x 25 mm) and BNO055 IMU (20 x 15 mm)
    for (pos = [[-25, -12.5], [25, -12.5], [-25, 12.5], [25, 12.5],
                [-10, 34], [10, 34]]) {
        translate([pos[0], pos[1], wall - 0.1])
            difference() {
                cylinder(h = 6.0, d = 6.5);
                translate([0, 0, 1.0])
                    cylinder(h = 6.0, d = 2.4);
            }
    }
}

/* ============================================================================
 * TOP-LEVEL RENDER DISPATCH
 * ============================================================================ */

if (render_mode == "assembled") {
    color("DimGray")
        translate([0, 0, -34.0])
            electronics_hub_tray();

    color("SteelBlue")
        tripod_base_housing();

    translate([0, 0, base_h + az_bearing_h + 3.0])
        rotate([0, 0, preview_az_angle]) {
            color("Silver")
                az_yoke_assembly();

            translate([0, 0, yoke_base_t + yoke_pivot_z])
                rotate([preview_el_angle, 0, 0])
                    translate([0, 0, -(boom_outer_mm + 20.0) / 2 + 8.0])
                        color("DarkOrange")
                            boom_clamp_cradle();
        }
} else if (render_mode == "print_plate") {
    translate([-75, -70, 0])
        tripod_base_housing();
    translate([75, -70, az_bearing_h + 2.0])
        az_yoke_assembly();
    translate([-75, 80, 0])
        boom_clamp_cradle();
    translate([75, 80, 0])
        electronics_hub_tray();
} else if (render_mode == "tripod_base") {
    tripod_base_housing();
} else if (render_mode == "az_yoke") {
    translate([0, 0, az_bearing_h + 2.0])
        az_yoke_assembly();
} else if (render_mode == "boom_clamp") {
    boom_clamp_cradle();
} else if (render_mode == "electronics_tray") {
    electronics_hub_tray();
}

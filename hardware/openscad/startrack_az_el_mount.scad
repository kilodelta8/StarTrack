/**
 * @file startrack_az_el_mount.scad
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Parametric 3D-printable Rev 1.0 Tripod Head Unit CAD for Star Track Az/El Rotator.
 * @details Models the finalized Rev 1.0 mechanical head unit built around:
 *          - 2x StepperOnline 17HS24-2104S-MG50 (50:1) or 17HS15-1584S-MG100 (100:1) planetary
 *            NEMA 17 motors (8 mm output shaft) mounted via 2x Pololu #2266 aluminum L-brackets.
 *          - 2x 8 mm rigid flange couplings (32 mm OD / 24 mm bolt circle diameter, 4x M4).
 *          - Impact 3/8"-16 tripod base plate interface & 51105 axial thrust bearing (25x42x11 mm).
 *          - SparkFun 6-wire capsule slip ring (12.5 mm body OD, 22 mm flange, 3x M3 @ 18 mm BCD).
 *          - 2x PiBot Mechanical Endstop V5 limit switch bosses (Azimuth & Elevation homing).
 *          Select PART_TO_RENDER ("assembly", "base_plate", "u_yoke", "boom_saddle") to preview
 *          the assembled rig or export individual support-free PETG/ASA STL print files.
 */

/* [Render Control] */
// Select complete preview or individual printable Rev 1.0 part
PART_TO_RENDER = "assembly"; // ["assembly", "base_plate", "u_yoke", "boom_saddle"]
// Preview azimuth rotation in degrees (assembly mode only)
PREVIEW_AZ_DEG = 25; // [0:360]
// Preview elevation angle in degrees (assembly mode only)
PREVIEW_EL_DEG = 35; // [0:180]
// Curve facet resolution
$fn = 72;

/* [Rev 1.0 Mechanical Hardware Constants (mm)] */
// Impact 3/8"-16 camera tripod stud clearance & recessed hex nut pocket
TRIPOD_STUD_DIA = 9.75;        // 3/8"-16 = 9.525 mm + clearance
TRIPOD_HEX_AF = 14.50;         // 3/8"-16 standard hex nut across flats
TRIPOD_PLATE_OD = 68.0;        // Impact 3/8"-16 round tripod base landing pad

// 51105 Axial Thrust Ball Bearing (25 mm ID x 42 mm OD x 11 mm H)
THRUST_51105_ID = 25.0;
THRUST_51105_OD = 42.35;       // 42.0 mm nominal + 0.35 mm PETG print clearance
THRUST_51105_H = 11.0;
THRUST_SEAT_DEPTH = 4.5;

// 8 mm Rigid Flange Coupling (32 mm OD, 24 mm BCD, 4x M4)
FLANGE_CPL_OD = 32.4;
FLANGE_CPL_BCD = 24.0;
FLANGE_CPL_SCREW_DIA = 4.3;
FLANGE_CPL_BOSS_OD = 16.4;

// SparkFun 6-Wire Capsule Slip Ring (12.5 mm body OD, 22 mm flange, 18 mm BCD)
SLIP_RING_BODY_DIA = 12.9;
SLIP_RING_FLANGE_BCD = 18.0;
SLIP_RING_SCREW_DIA = 3.2;

// Pololu #2266 NEMA 17 L-Bracket base mounting slots (42.3 mm width, 31.0 mm M3 pattern)
POLOLU_2266_W = 42.6;
POLOLU_2266_BASE_HOLE_PITCH_X = 31.0;
POLOLU_2266_BASE_HOLE_PITCH_Y = 20.0;
POLOLU_2266_SCREW_DIA = 3.4;

// NEMA 17 planetary gearbox face clearance (MG50/MG100: 42 mm square, 22 mm boss, 31 mm BCD)
NEMA17_BOLT_SPACING = 31.0;
NEMA17_PILOT_DIA = 22.4;
NEMA17_SCREW_DIA = 3.4;

// PiBot Mechanical Endstop V5 mounting holes (20 mm pitch, 2x M3)
ENDSTOP_HOLE_PITCH = 20.0;
ENDSTOP_SCREW_DIA = 3.2;

// Elevation idler bearing (608-2RS: 8 mm ID x 22 mm OD x 7 mm H)
EL_IDLER_BEARING_OD = 22.3;
EL_IDLER_BEARING_H = 7.3;
EL_SHAFT_DIA = 8.2;

/* [Yagi Antenna Boom & Counterweight Parameters (mm)] */
// Boom cross-section geometry
BOOM_SHAPE = "square"; // ["square", "round"]
// Boom outer width/diameter (20.0 mm Arrow / 25.4 mm 1-inch tube, includes 0.4 mm clearance)
BOOM_OUTER_MM = 20.4;
// Rear counterweight threaded rod socket (M12 = 12.4 mm or 1/2"-13 = 13.1 mm)
COUNTERWEIGHT_ROD_DIA = 12.4;

/* [Primary Structural Dimensions (mm)] */
BASE_W = 124.0;
BASE_D = 124.0;
BASE_T = 16.0;

YOKE_INNER_W = 94.0;
YOKE_ARM_T = 12.0;
YOKE_ARM_W = 64.0;
YOKE_BASE_T = 12.0;
YOKE_PIVOT_Z = 98.0;

/* ============================================================================
 * SHARED GEOMETRY PRIMITIVES
 * ============================================================================ */

module rounded_rect_prism(w, d, h, r) {
    hull() {
        for (sx = [-1, 1], sy = [-1, 1]) {
            translate([sx * (w / 2 - r), sy * (d / 2 - r), 0])
                cylinder(h = h, r = r);
        }
    }
}

module hex_nut_pocket(across_flats, depth) {
    cylinder(h = depth, r = across_flats / (2 * cos(30)), $fn = 6);
}

module rigid_flange_bolt_pattern(h = 24) {
    // Center shaft boss clearance + 4x M4 holes on 24 mm BCD
    cylinder(h = h, d = FLANGE_CPL_BOSS_OD, center = true);
    for (a = [45, 135, 225, 315]) {
        rotate([0, 0, a])
            translate([FLANGE_CPL_BCD / 2, 0, 0])
                cylinder(h = h, d = FLANGE_CPL_SCREW_DIA, center = true);
    }
}

module pololu_2266_mount_holes(h = 24) {
    // 4x M3 base holes matching Pololu #2266 NEMA 17 L-Bracket footprint
    for (sx = [-1, 1], sy = [-1, 1]) {
        translate([sx * POLOLU_2266_BASE_HOLE_PITCH_X / 2,
                   sy * POLOLU_2266_BASE_HOLE_PITCH_Y / 2, 0])
            cylinder(h = h, d = POLOLU_2266_SCREW_DIA, center = true);
    }
}

module nema17_face_pattern(h = 24) {
    cylinder(h = h, d = NEMA17_PILOT_DIA, center = true);
    for (sx = [-1, 1], sy = [-1, 1]) {
        translate([sx * NEMA17_BOLT_SPACING / 2, sy * NEMA17_BOLT_SPACING / 2, 0])
            cylinder(h = h, d = NEMA17_SCREW_DIA, center = true);
    }
}

module pibot_endstop_boss(h = 9.0) {
    difference() {
        rounded_rect_prism(28.0, 12.0, h, 3.0);
        for (sx = [-1, 1]) {
            translate([sx * ENDSTOP_HOLE_PITCH / 2, 0, -1])
                cylinder(h = h + 2, d = ENDSTOP_SCREW_DIA);
        }
    }
}

/* ============================================================================
 * PART 1: TRIPOD BASE PLATE (Impact 3/8"-16 + 51105 Thrust Bearing + Slip Ring)
 * ============================================================================ */

module tripod_base_plate() {
    difference() {
        union() {
            // Main structural tripod plate (124 x 124 x 16 mm)
            rounded_rect_prism(BASE_W, BASE_D, BASE_T, 7.0);

            // Raised 51105 axial thrust bearing housing collar
            translate([0, 0, BASE_T - 0.1])
                cylinder(h = THRUST_SEAT_DEPTH + 2.1, d = THRUST_51105_OD + 14.0);

            // Azimuth homing PiBot Mechanical Endstop V5 mounting boss (+Y side)
            translate([0, THRUST_51105_OD / 2 + 16.0, BASE_T - 0.1])
                pibot_endstop_boss(h = 10.0);
        }

        // Central SparkFun 6-wire capsule slip ring pass-through bore (12.9 mm)
        translate([0, 0, -1])
            cylinder(h = BASE_T + THRUST_SEAT_DEPTH + 6.0, d = SLIP_RING_BODY_DIA);

        // Slip-ring flange 3x M3 mounting holes (18 mm BCD, 120 deg spacing)
        for (a = [0, 120, 240]) {
            rotate([0, 0, a])
                translate([SLIP_RING_FLANGE_BCD / 2, 0, -1])
                    cylinder(h = BASE_T + 2.0, d = SLIP_RING_SCREW_DIA);
        }

        // Upper 51105 axial thrust bearing seat pocket (42.35 mm OD x 4.5 mm deep)
        translate([0, 0, BASE_T + 2.0 - 0.05])
            cylinder(h = THRUST_SEAT_DEPTH + 1.0, d = THRUST_51105_OD);

        // Underside Pololu #2266 NEMA 17 L-Bracket mounting pattern for Azimuth MG50/MG100 motor
        translate([0, -34.0, BASE_T / 2])
            pololu_2266_mount_holes(h = BASE_T + 4.0);

        // Underside Impact 3/8"-16 tripod stud mounting holes (offset dual pattern + corner M5)
        // Rear tripod bridge stud bore + recessed 3/8"-16 hex nut pocket
        translate([0, 44.0, -1]) {
            cylinder(h = BASE_T + 2.0, d = TRIPOD_STUD_DIA);
            translate([0, 0, BASE_T - 7.5])
                hex_nut_pocket(TRIPOD_HEX_AF, 9.0);
        }

        // Standard 4x M5 bolt circle (R = 32 mm) for Impact / aluminum adapter plate
        for (a = [45, 135, 225, 315]) {
            rotate([0, 0, a])
                translate([32.0, 0, -1])
                    cylinder(h = BASE_T + 2.0, d = 5.3);
        }

        // Corner 4x M5 enclosure standoff holes (104 x 104 mm) for ESP32-S3/TMC2209 hub box
        for (sx = [-1, 1], sy = [-1, 1]) {
            translate([sx * 52.0, sy * 52.0, -1])
                cylinder(h = BASE_T + 2.0, d = 5.3);
        }
    }
}

/* ============================================================================
 * PART 2: AZ/EL ROTATING U-YOKE (Flange Coupling + Pololu #2266 El Drive)
 * ============================================================================ */

module yoke_arm(is_drive_side = false) {
    difference() {
        union() {
            // Upright column with circular top boss around elevation pivot axis
            hull() {
                translate([-YOKE_ARM_W / 2, 0, 0])
                    cube([YOKE_ARM_W, YOKE_ARM_T, 14.0]);
                translate([0, 0, YOKE_PIVOT_Z])
                    rotate([-90, 0, 0])
                        cylinder(h = YOKE_ARM_T, d = YOKE_ARM_W);
            }

            // Internal gusset rib strengthening root bending moment
            hull() {
                translate([-YOKE_ARM_W / 2 + 8.0, 0, 0])
                    cube([YOKE_ARM_W - 16.0, YOKE_ARM_T + 14.0, 4.0]);
                translate([-YOKE_ARM_W / 2 + 8.0, 0, 34.0])
                    cube([YOKE_ARM_W - 16.0, YOKE_ARM_T, 4.0]);
            }

            // Elevation homing PiBot Mechanical Endstop V5 boss on idler arm inner wall
            if (!is_drive_side) {
                translate([0, YOKE_ARM_T + 5.0, YOKE_PIVOT_Z - 38.0])
                    rotate([90, 0, 0])
                        pibot_endstop_boss(h = 8.0);
            }
        }

        // Elevation 8 mm shaft clearance bore
        translate([0, -2, YOKE_PIVOT_Z])
            rotate([-90, 0, 0])
                cylinder(h = YOKE_ARM_T + 20.0, d = EL_SHAFT_DIA + 2.0);

        if (is_drive_side) {
            // Direct NEMA 17 planetary gearbox face pattern + Pololu #2266 L-bracket anchor holes
            translate([0, YOKE_ARM_T / 2, YOKE_PIVOT_Z])
                rotate([90, 0, 0])
                    nema17_face_pattern(h = YOKE_ARM_T + 20.0);

            translate([0, YOKE_ARM_T / 2, 42.0])
                rotate([90, 0, 0])
                    pololu_2266_mount_holes(h = YOKE_ARM_T + 20.0);
        } else {
            // 608-2RS elevation idler bearing seat on inner face
            translate([0, YOKE_ARM_T - EL_IDLER_BEARING_H + 0.1, YOKE_PIVOT_Z])
                rotate([-90, 0, 0])
                    cylinder(h = EL_IDLER_BEARING_H + 2.0, d = EL_IDLER_BEARING_OD);

            // Weight-reduction window on idler column
            hull() {
                translate([0, -2, 36.0])
                    rotate([-90, 0, 0])
                        cylinder(h = YOKE_ARM_T + 20.0, d = 20.0);
                translate([0, -2, YOKE_PIVOT_Z - 36.0])
                    rotate([-90, 0, 0])
                        cylinder(h = YOKE_ARM_T + 20.0, d = 20.0);
            }
        }
    }
}

module az_el_u_yoke() {
    yoke_total_w = YOKE_INNER_W + 2 * YOKE_ARM_T;

    difference() {
        union() {
            // Horizontal U-yoke base bridge
            rounded_rect_prism(yoke_total_w, YOKE_ARM_W, YOKE_BASE_T, 6.0);

            // Lower bearing landing boss riding on the 51105 axial thrust bearing top washer
            translate([0, 0, -4.0])
                cylinder(h = 4.1, d = THRUST_51105_OD - 1.0);

            // Azimuth homing trigger tab protruding on +Y edge to actuate PiBot Endstop V5
            translate([-5.0, YOKE_ARM_W / 2 - 2.0, -4.0])
                cube([10.0, 12.0, 8.0]);

            // Left arm: Elevation MG50/MG100 drive side (-X)
            translate([-yoke_total_w / 2, 0, YOKE_BASE_T - 0.1])
                rotate([0, 0, -90])
                    yoke_arm(is_drive_side = true);

            // Right arm: Elevation 608-2RS idler + PiBot Endstop side (+X)
            translate([yoke_total_w / 2, 0, YOKE_BASE_T - 0.1])
                rotate([0, 0, 90])
                    yoke_arm(is_drive_side = false);
        }

        // 8 mm Rigid Flange Coupling bolt pattern (32 mm OD recess + 4x M4 @ 24 mm BCD)
        translate([0, 0, YOKE_BASE_T / 2])
            rigid_flange_bolt_pattern(h = YOKE_BASE_T + 14.0);

        translate([0, 0, YOKE_BASE_T - 3.5])
            cylinder(h = 4.5, d = FLANGE_CPL_OD);
    }
}

/* ============================================================================
 * PART 3: YAGI BOOM SADDLE (8 mm Flange Coupling + Counterweight + Coax Clip)
 * ============================================================================ */

module yagi_boom_saddle() {
    saddle_w = YOKE_INNER_W - 10.0;
    saddle_l = 88.0;
    saddle_h = BOOM_OUTER_MM + 22.0;
    pivot_z = saddle_h / 2 - 7.0;

    difference() {
        union() {
            // Main split boom-clamping block
            rounded_rect_prism(saddle_w, saddle_l, saddle_h, 5.0);

            // Rear counterweight rod boss (-Y end) for static boom balancing
            translate([0, -saddle_l / 2 - 18.0, saddle_h / 2])
                rotate([-90, 0, 0])
                    cylinder(h = 24.0, d = COUNTERWEIGHT_ROD_DIA + 12.0);

            // Coax LMR-240 / RG-58 strain-relief saddle (+X side)
            translate([saddle_w / 2 - 1.0, -20.0, saddle_h / 2])
                rotate([0, 90, 0])
                    cylinder(h = 10.0, d = 16.0);

            // Elevation 0-deg homing actuator tab (+X side) for PiBot Endstop V5
            translate([saddle_w / 2 - 2.0, 18.0, pivot_z - 16.0])
                cube([8.0, 10.0, 12.0]);
        }

        // Elevation horizontal 8 mm drive shaft bore along X axis
        translate([-saddle_w / 2 - 2.0, 0, pivot_z])
            rotate([0, 90, 0])
                cylinder(h = saddle_w + 4.0, d = EL_SHAFT_DIA);

        // Left face (-X): 8 mm Rigid Flange Coupling (32 mm OD / 24 mm BCD, 4x M4)
        translate([-saddle_w / 2 + 6.0, 0, pivot_z])
            rotate([0, 90, 0])
                rigid_flange_bolt_pattern(h = 18.0);
        translate([-saddle_w / 2 - 0.5, 0, pivot_z])
            rotate([0, 90, 0])
                cylinder(h = 3.5, d = FLANGE_CPL_OD);

        // Yagi antenna boom channel along Y axis (square or round)
        translate([0, 0, saddle_h - BOOM_OUTER_MM / 2 - 4.0]) {
            if (BOOM_SHAPE == "square") {
                cube([BOOM_OUTER_MM, saddle_l + 6.0, BOOM_OUTER_MM], center = true);
            } else {
                rotate([90, 0, 0])
                    cylinder(h = saddle_l + 6.0, d = BOOM_OUTER_MM, center = true);
            }
        }

        // Top relief slot for positive clamping force
        translate([0, 0, saddle_h - 2.0])
            cube([BOOM_OUTER_MM - 4.0, saddle_l + 6.0, 10.0], center = true);

        // 4x M5 clamping through-bolts + recessed hex nut traps
        for (sy = [-26.0, 26.0], sx = [-1, 1]) {
            translate([sx * (BOOM_OUTER_MM / 2 + 9.0), sy, -1]) {
                cylinder(h = saddle_h + 4.0, d = 5.3);
                hex_nut_pocket(8.2, 5.0);
            }
        }

        // Counterweight threaded-rod socket bore + M4 locking cross-bolt
        translate([0, -saddle_l / 2 - 20.0, saddle_h / 2])
            rotate([-90, 0, 0])
                cylinder(h = 28.0, d = COUNTERWEIGHT_ROD_DIA);
        translate([0, -saddle_l / 2 - 10.0, -1])
            cylinder(h = saddle_h + 2.0, d = 4.2);

        // Coax tie-down bore (6.5 mm)
        translate([saddle_w / 2 + 4.0, -20.0, saddle_h / 2])
            rotate([90, 0, 0])
                cylinder(h = 22.0, d = 6.5, center = true);
    }
}

/* ============================================================================
 * PART_TO_RENDER DISPATCHER
 * ============================================================================ */

if (PART_TO_RENDER == "assembly") {
    // Tripod base plate + 51105 thrust bearing seat
    color("SteelBlue")
        tripod_base_plate();

    // 51105 thrust bearing visual placeholder ring
    color("DimGray")
        translate([0, 0, BASE_T + 2.0])
            difference() {
                cylinder(h = THRUST_51105_H, d = 42.0);
                translate([0, 0, -1])
                    cylinder(h = THRUST_51105_H + 2.0, d = THRUST_51105_ID);
            }

    // Rotating azimuth U-yoke + pivoting elevation boom saddle
    translate([0, 0, BASE_T + 2.0 + THRUST_51105_H + 4.0])
        rotate([0, 0, PREVIEW_AZ_DEG]) {
            color("Silver")
                az_el_u_yoke();

            translate([0, 0, YOKE_BASE_T + YOKE_PIVOT_Z])
                rotate([PREVIEW_EL_DEG, 0, 0])
                    translate([0, 0, -((BOOM_OUTER_MM + 22.0) / 2 - 7.0)])
                        color("DarkOrange")
                            yagi_boom_saddle();
        }
} else if (PART_TO_RENDER == "base_plate") {
    tripod_base_plate();
} else if (PART_TO_RENDER == "u_yoke") {
    translate([0, 0, 4.0])
        az_el_u_yoke();
} else if (PART_TO_RENDER == "boom_saddle") {
    yagi_boom_saddle();
}

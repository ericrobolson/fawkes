const std = @import("std");
const flags = &.{ "-std=c++20", "-fno-exceptions", "-fno-rtti", "-Wall", "-Wextra", "-Wconversion", "-Werror", "-pedantic-errors" };

pub fn build(b: *std.Build) void {
    const game = b.option([]const u8, "game", "Generated directory") orelse "generated/rock-paper-scissors";
    const target = b.standardTargetOptions(.{});
    const opt = b.standardOptimizeOption(.{});
    const lib = b.addStaticLibrary(.{ .name = "game", .target = target, .optimize = opt });
    const play = b.addExecutable(.{ .name = "play", .target = target, .optimize = opt });
    const tests = b.addExecutable(.{ .name = "tests", .target = target, .optimize = opt });
    const root: std.Build.LazyPath = .{ .cwd_relative = game };
    for ([_]*std.Build.Step.Compile{ lib, play, tests }) |unit| {
        unit.linkLibCpp();
        unit.addIncludePath(b.path("runtime"));
        unit.addIncludePath(root.path(b, "include"));
        unit.addIncludePath(root);
    }
    lib.addCSourceFile(.{ .file = root.path(b, "src/game.cpp"), .flags = flags });
    play.addCSourceFile(.{ .file = b.path("runner/main.cpp"), .flags = flags });
    if (b.option(bool, "combat", "Run Combat Sandbox suite") orelse false) {
        tests.addCSourceFile(.{ .file = b.path("tests/combat.cpp"), .flags = flags });
    } else {
        tests.addCSourceFile(.{ .file = b.path("tests/main.cpp"), .flags = flags });
        tests.addCSourceFile(.{ .file = b.path("tests/json.cpp"), .flags = flags });
        tests.addCSourceFile(.{ .file = b.path("tests/abi.c"), .flags = &.{ "-std=c11", "-Wall", "-Wextra", "-Werror" } });
    }
    play.linkLibrary(lib);
    tests.linkLibrary(lib);
    b.installArtifact(lib);
    b.installArtifact(play);
    const run = b.addRunArtifact(tests);
    b.step("test", "Run C++ suite").dependOn(&run.step);
}

val gexTablesDir: File = run {
    val prop = providers.gradleProperty("gexTablesDir").orNull
    if (prop != null) file(prop) else file("../../build/linux")
}

fun tableArg(name: String, filename: String): String =
    "-D$name=${File(gexTablesDir, filename).absolutePath}"

plugins {
    id("com.android.application")
}

android {
    namespace = "com.gex.port"
    compileSdk = 36
    ndkVersion = "27.2.12479018"

    defaultConfig {
        applicationId = "com.gex.port"
        minSdk = 24
        targetSdk = 35
        versionCode = 2
        versionName = "1.0.2"

        ndk {
            abiFilters += listOf("arm64-v8a", "armeabi-v7a")
        }

        externalNativeBuild {
            cmake {
                arguments(
                    "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON",
                    "-DGEX_PLATFORM_BACKEND=SDL2",
                    "-DGEX_ENABLE_FFMPEG=OFF",
                    "-DBUILD_TESTING=OFF",
                    tableArg("GEX_OBJECT_DEFINITIONS", "retail-object-definitions.bin"),
                    tableArg("GEX_PLAYER_STATES", "retail-player-states.bin"),
                    tableArg("GEX_STATE_NAMES", "retail-state-names.bin"),
                    tableArg("GEX_TILE_ATTRIBUTES", "retail-tile-attributes.bin"),
                    tableArg("GEX_SCRIPT_TABLES", "retail-script-tables.bin"),
                    tableArg("GEX_SCRIPT_ROUTINES", "script-routines.bin"),
                    tableArg("GEX_CORNER_MOTION", "retail-corner-motion.bin"),
                    tableArg("GEX_PLAYER_MOTION", "player-motion.bin"),
                    tableArg("GEX_OBJECT_RUNTIME", "object-runtime.bin"),
                    tableArg("GEX_COLLISION_EFFECTS", "collision-effects.bin"),
                    tableArg("GEX_OBJECT_EFFECTS", "object-effects.bin"),
                    tableArg("GEX_OBJECT_PALETTES", "object-palettes.bin"),
                    tableArg("GEX_VOICE_SITUATIONS", "retail-voice-situations.bin"),
                    tableArg("GEX_LEVEL_SELECTOR", "retail-level-selector.bin"),
                    tableArg("GEX_MENU_GRAPHICS", "retail-menu-graphics.bin"),
                    tableArg("GEX_TITLE_DATA", "retail-title-data.bin"),
                    tableArg("GEX_PLAYER_EFFECTS", "retail-player-effects-full.bin"),
                    tableArg("GEX_HUB_TV", "retail-hub-tv.bin"),
                    tableArg("GEX_RESULTS_UI", "retail-results-ui.bin"),
                    tableArg("GEX_ENCOUNTER_MOTION", "encounter-motion.bin"),
                )
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
        }
        debug {
            isMinifyEnabled = false
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    externalNativeBuild {
        cmake {
            path = file("../../CMakeLists.txt")
            version = "3.22.1"
        }
    }

    sourceSets {
        getByName("main") {
            java.srcDirs(
                "src/main/java",
                "../../third_party/SDL2/android-project/app/src/main/java",
            )
        }
    }
}

dependencies {
    implementation("com.github.Swordfish90:RadialGamePad:2.0.0")
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-android:1.9.0")
    implementation("androidx.appcompat:appcompat:1.7.0")
    implementation("androidx.activity:activity-ktx:1.10.1")
    implementation("androidx.documentfile:documentfile:1.0.1")
    implementation("androidx.lifecycle:lifecycle-runtime-ktx:2.8.7")
    implementation("androidx.core:core-ktx:1.15.0")
}

plugins {
    id("com.android.application")
}

val bgfxNoticesDir = layout.buildDirectory.dir("generated/bgfx-notices")
val bgfxTests = providers.gradleProperty("bgfxTests").orNull == "true"
val testAbi = providers.gradleProperty("bgfxTestAbi").orNull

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
            abiFilters += if (bgfxTests && testAbi != null) listOf(testAbi) else listOf("arm64-v8a", "armeabi-v7a")
        }

        externalNativeBuild {
            cmake {
                arguments(
                    "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON",
                    "-DGEX_PLATFORM_BACKEND=SDL2",
                    "-DGEX_ENABLE_BGFX=ON",
                    "-DGEX_BGFX_NOTICE_DIRECTORY=${bgfxNoticesDir.get().asFile}",
                    "-DGEX_BGFX_ANDROID_TEST=$bgfxTests",
                    "-DGEX_ENABLE_FFMPEG=OFF",
                    "-DBUILD_TESTING=OFF",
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
            version = "3.31.6"
        }
    }

    sourceSets {
        getByName("debug").assets.srcDir(bgfxNoticesDir.get().dir("Debug").asFile)
        getByName("release").assets.srcDir(bgfxNoticesDir.get().dir("RelWithDebInfo").asFile)
        if (bgfxTests) {
            getByName("debug") {
                java.srcDir("src/bgfxTest/java")
                manifest.srcFile("src/bgfxTest/AndroidManifest.xml")
            }
        }
        getByName("main") {
            java.srcDirs(
                "src/main/java",
                "../../third_party/SDL2/android-project/app/src/main/java",
            )
        }
    }
}

for (variant in listOf("Debug", "Release")) {
    tasks.matching { it.name == "merge${variant}Assets" }.configureEach {
        dependsOn("externalNativeBuild$variant")
    }
}

dependencies {
}

val binAndroidDir = rootProject.file("../bin/Android")

val copyDebugApkToBin by tasks.registering(Copy::class) {
    from(layout.buildDirectory.file("outputs/apk/debug/app-debug.apk"))
    into(binAndroidDir)
    rename { if (bgfxTests) "gex-bgfx-test.apk" else "gex-debug.apk" }
}

val copyReleaseApkToBin by tasks.registering(Copy::class) {
    from(layout.buildDirectory.dir("outputs/apk/release")) {
        include("*.apk")
    }
    into(binAndroidDir)
    rename { "gex-release.apk" }
}

tasks.matching { it.name == "assembleDebug" }.configureEach {
    finalizedBy(copyDebugApkToBin)
}

tasks.matching { it.name == "assembleRelease" }.configureEach {
    finalizedBy(copyReleaseApkToBin)
}

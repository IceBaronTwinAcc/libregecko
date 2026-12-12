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
}

val binAndroidDir = rootProject.file("../bin/Android")

val copyDebugApkToBin by tasks.registering(Copy::class) {
    from(layout.buildDirectory.file("outputs/apk/debug/app-debug.apk"))
    into(binAndroidDir)
    rename { "gex-debug.apk" }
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

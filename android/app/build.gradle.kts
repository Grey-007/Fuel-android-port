plugins {
    id("com.android.application")
}

android {
    namespace = "io.github.grey007.fuel"
    compileSdk = 34

    val envNdkVer = System.getenv("ANDROID_NDK_VERSION")
    if (!envNdkVer.isNullOrBlank()) {
        ndkVersion = envNdkVer
    }

    defaultConfig {
        applicationId = "io.github.grey007.fuel"
        minSdk = 24
        targetSdk = 34
        versionCode = 2
        versionName = "0.8.0-alpha"

        ndk {
            abiFilters += listOf("arm64-v8a")
        }

        externalNativeBuild {
            cmake {
                arguments += listOf("-DFUEL_BUILD_HARNESSES=OFF")
            }
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }

    val ksPath = System.getenv("FUEL_KEYSTORE_PATH")
    if (!ksPath.isNullOrBlank() && file(ksPath).exists()) {
        signingConfigs {
            create("release") {
                storeFile = file(ksPath)
                storePassword = System.getenv("FUEL_KEYSTORE_PASS") ?: "android"
                keyAlias = System.getenv("FUEL_KEY_ALIAS") ?: "fuelrelease"
                keyPassword = System.getenv("FUEL_KEY_PASS") ?: "android"
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            val relSign = signingConfigs.findByName("release")
            if (relSign != null) {
                signingConfig = relSign
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            val envCmakeVer = System.getenv("ANDROID_CMAKE_VERSION")
            if (!envCmakeVer.isNullOrBlank()) {
                version = envCmakeVer
            }
        }
    }
}

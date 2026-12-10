plugins {
    id("com.android.application")
}

android {
    namespace = "io.github.grey007.fuel"
    compileSdk = 34

    defaultConfig {
        applicationId = "io.github.grey007.fuel"
        minSdk = 24
        targetSdk = 34
        versionCode = 1
        versionName = "0.5.0-alpha"

        ndk {
            abiFilters += listOf("arm64-v8a")
        }

        externalNativeBuild {
            cmake {
                arguments += listOf("-DFUEL_BUILD_HARNESSES=OFF")
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
        }
    }
}

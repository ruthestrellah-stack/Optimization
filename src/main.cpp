name: Build Grayground Optimizer

on:
  workflow_dispatch:
  push:
    branches:
      - "**"

jobs:
  build:
    strategy:
      fail-fast: false
      matrix:
        config:
          - name: Windows
            os: windows-latest
          - name: Android32
            os: ubuntu-latest
            target: Android32
          - name: Android64
            os: ubuntu-latest
            target: Android64

    name: Build ${{ matrix.config.name }}
    runs-on: ${{ matrix.config.os }}

    steps:
      - uses: actions/checkout@v4

      - name: Create mod files
        shell: bash
        run: |
          rm -rf src
          mkdir -p src
          cat > mod.json <<'EOF_MODJSON'
          {
          	"geode": "6.1.0",
          	"gd": {
          		"win": "*",
          		"android": "*",
          		"mac": "*",
          		"ios": "*"
          	},
          	"version": "v1.0.0",
          	"id": "usuario.graygroundoptimizer",
          	"name": "Grayground Optimizer",
          	"developer": "Usuario",
          	"description": "Optimiza Geometry Dash en celulares: modo rendimiento, sin particulas, sin estelas, sin temblor de camara y limite de FPS para ahorrar bateria.",
          	"tags": ["utility"],
          	"settings": {
          		"performance-mode": {
          			"type": "bool",
          			"name": "Modo rendimiento del juego",
          			"description": "Fuerza el modo de rendimiento propio de Geometry Dash, que quita varios efectos visuales.",
          			"default": true
          		},
          		"no-particles": {
          			"type": "bool",
          			"name": "Quitar particulas",
          			"description": "No dibuja particulas, en el menu ni en los niveles. Es lo que mas ayuda en celulares lentos.",
          			"default": true
          		},
          		"no-trails": {
          			"type": "bool",
          			"name": "Quitar estelas del jugador",
          			"description": "Oculta la estela normal y la de la nave. La estela de la wave no se toca para no afectar el juego.",
          			"default": false
          		},
          		"no-shake": {
          			"type": "bool",
          			"name": "Quitar temblor de camara",
          			"description": "Desactiva el temblor de pantalla de los niveles.",
          			"default": true
          		},
          		"fps-limit": {
          			"type": "bool",
          			"name": "Limitar FPS",
          			"description": "Activa los limites de FPS de abajo. Menos FPS gasta menos bateria y calienta menos.",
          			"default": true
          		},
          		"fps-game": {
          			"type": "int",
          			"name": "FPS dentro de niveles",
          			"description": "FPS maximos mientras juegas un nivel.",
          			"default": 60,
          			"min": 15,
          			"max": 240
          		},
          		"fps-menu": {
          			"type": "int",
          			"name": "FPS en menus",
          			"description": "FPS maximos en los menus. Un valor bajo ahorra bateria.",
          			"default": 30,
          			"min": 15,
          			"max": 120
          		}
          	}
          }
          EOF_MODJSON
          cat > CMakeLists.txt <<'EOF_CMAKE'
          cmake_minimum_required(VERSION 3.21)
          set(CMAKE_CXX_STANDARD 20)
          set(CMAKE_CXX_STANDARD_REQUIRED ON)
          set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
          set(CMAKE_CXX_VISIBILITY_PRESET hidden)

          project(GraygroundOptimizer VERSION 1.0.0)

          file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
          add_library(${PROJECT_NAME} SHARED ${SOURCES})

          if (NOT DEFINED ENV{GEODE_SDK})
              message(FATAL_ERROR "Unable to find Geode SDK! Define the GEODE_SDK environment variable.")
          endif()

          add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
          setup_geode_mod(${PROJECT_NAME})
          EOF_CMAKE
          cat > src/main.cpp <<'EOF_MAINCPP'
          // Grayground Optimizer
          // Optimizacion para celulares: modo rendimiento, sin particulas, sin estelas,
          // sin temblor de camara y limite de FPS. Los ajustes estan en la pagina del mod en Geode.

          #include <Geode/Geode.hpp>
          #include <Geode/modify/AppDelegate.hpp>
          #include <Geode/modify/CCParticleSystemQuad.hpp>
          #include <Geode/modify/GJBaseGameLayer.hpp>
          #include <Geode/modify/PlayerObject.hpp>
          #include <Geode/modify/PlayLayer.hpp>

          #include <algorithm>

          using namespace geode::prelude;

          namespace opt {
              struct Config {
                  bool performanceMode = true;
                  bool noParticles = true;
                  bool noTrails = false;
                  bool noShake = true;
                  bool fpsLimit = true;
                  int fpsGame = 60;
                  int fpsMenu = 30;
              };

              inline Config cfg;

              // Se leen una vez por cambio de pantalla para no consultar los ajustes en cada frame
              inline void refresh() {
                  auto mod = Mod::get();
                  cfg.performanceMode = mod->getSettingValue<bool>("performance-mode");
                  cfg.noParticles = mod->getSettingValue<bool>("no-particles");
                  cfg.noTrails = mod->getSettingValue<bool>("no-trails");
                  cfg.noShake = mod->getSettingValue<bool>("no-shake");
                  cfg.fpsLimit = mod->getSettingValue<bool>("fps-limit");
                  cfg.fpsGame = static_cast<int>(mod->getSettingValue<int64_t>("fps-game"));
                  cfg.fpsMenu = static_cast<int>(mod->getSettingValue<int64_t>("fps-menu"));
              }

              inline void applyPerformanceMode() {
                  static bool saved = false;
                  static bool original = false;
                  auto gm = GameManager::get();
                  if (cfg.performanceMode) {
                      if (!saved) {
                          original = gm->m_performanceMode;
                          saved = true;
                      }
                      gm->m_performanceMode = true;
                  } else if (saved) {
                      gm->m_performanceMode = original;
                      saved = false;
                  }
              }

              inline void applyFps(bool inLevel) {
                  static bool changed = false;
                  auto director = CCDirector::sharedDirector();
                  if (cfg.fpsLimit) {
                      int fps = std::max(10, inLevel ? cfg.fpsGame : cfg.fpsMenu);
                      director->setAnimationInterval(1.0 / static_cast<double>(fps));
                      changed = true;
                  } else if (changed) {
                      director->setAnimationInterval(1.0 / 60.0);
                      changed = false;
                  }
              }
          }

          // Aplica los ajustes cada vez que cambia la pantalla
          class $modify(OptAppDelegate, AppDelegate) {
              void willSwitchToScene(CCScene* scene) {
                  AppDelegate::willSwitchToScene(scene);
                  opt::refresh();
                  opt::applyPerformanceMode();
                  bool inLevel = scene && scene->getChildByType<PlayLayer>(0) != nullptr;
                  opt::applyFps(inLevel);
              }
          };

          // No dibujar particulas
          class $modify(OptParticles, CCParticleSystemQuad) {
              void draw() {
                  if (opt::cfg.noParticles) return;
                  CCParticleSystemQuad::draw();
              }
          };

          // Sin temblor de camara
          class $modify(OptGameLayer, GJBaseGameLayer) {
              void shakeCamera(float duration, float strength, float interval) {
                  if (opt::cfg.noShake) return;
                  GJBaseGameLayer::shakeCamera(duration, strength, interval);
              }
          };

          // Ocultar estelas del jugador (la de la wave no se toca)
          class $modify(OptPlayer, PlayerObject) {
              void update(float dt) {
                  PlayerObject::update(dt);
                  if (opt::cfg.noTrails) {
                      if (m_regularTrail) m_regularTrail->setVisible(false);
                      if (m_shipStreak) m_shipStreak->setVisible(false);
                  }
              }
          };
          EOF_MAINCPP

      - name: Build the mod
        uses: geode-sdk/build-geode-mod@main
        with:
          combine: true
          target: ${{ matrix.config.target }}

  package:
    name: Package builds
    runs-on: ubuntu-latest
    needs: ["build"]

    steps:
      - uses: geode-sdk/build-geode-mod/combine@main
        id: build

      - name: Upload artifact
        uses: actions/upload-artifact@v4
        with:
          name: Build Output
          path: ${{ steps.build.outputs.build-output }}

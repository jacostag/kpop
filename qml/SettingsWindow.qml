import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Window {
  id: settingsWin
  title: "KPop Settings"
  width: 700
  height: 560
  minimumWidth: 580
  minimumHeight: 460
  visible: false

  onClosing: function(close) {
    close.accepted = false
    settingsWin.hide()
  }

  function saveGeneral() {
    configManager.saveGeneralSettings(
      autoPopupSwitch.checked,
      debounceSpin.value,
      minCharsSpin.value,
      maxCharsSpin.value,
      dismissSecSpin.value * 1000,
      klipperSwitch.checked,
      searchUrlField.text
    )
  }

  function saveWayland() {
    configManager.saveWaylandSettings(
      layerCombo.currentValue,
      offsetSpin.value,
      themeCombo.currentValue,
      backendCombo.currentValue
    )
  }

  function actionsForCategory(cat) {
    const out = []
    const all = configManager.allActionsModel
    for (let i = 0; i < all.length; ++i) {
      if (all[i].category === cat) {
        out.push(all[i])
      }
    }
    return out
  }

  ColumnLayout {
    anchors.fill: parent
    anchors.margins: 12
    spacing: 10

    TabBar {
      id: tabBar
      Layout.fillWidth: true

      TabButton { text: "General & Trigger" }
      TabButton { text: "Actions" }
      TabButton { text: "Appearance & Wayland" }
      TabButton { text: "Exclusions" }
    }

    StackLayout {
      Layout.fillWidth: true
      Layout.fillHeight: true
      currentIndex: tabBar.currentIndex

      // Tab 0: General & Trigger
      ScrollView {
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
          width: parent.width - 16
          spacing: 12

          GroupBox {
            title: "Startup & Activation"
            Layout.fillWidth: true

            ColumnLayout {
              anchors.fill: parent
              spacing: 8

              Switch {
                id: autoPopupSwitch
                text: "Enable automatic popup on text selection"
                checked: configManager.autoPopupEnabled
                onToggled: settingsWin.saveGeneral()
              }

              Switch {
                id: autostartSwitch
                text: "Autostart KPop on Plasma login (systemd --user)"
                checked: configManager.autostartEnabled
                onToggled: configManager.setAutostartEnabled(checked)
              }

              Switch {
                id: klipperSwitch
                text: "Use Klipper D-Bus fallback when unfocused Wayland reads are stale"
                checked: configManager.klipperFallback
                onToggled: settingsWin.saveGeneral()
              }
            }
          }

          GroupBox {
            title: "Auto-Dismiss Timer"
            Layout.fillWidth: true

            ColumnLayout {
              anchors.fill: parent
              spacing: 6

              RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Label { text: "Dismiss after:" }

                Slider {
                  id: dismissSlider
                  Layout.fillWidth: true
                  from: 0
                  to: 60
                  stepSize: 1
                  value: Math.round(configManager.dismissTimeoutMs / 1000)
                  onMoved: {
                    dismissSecSpin.value = Math.round(value)
                    settingsWin.saveGeneral()
                  }
                }

                SpinBox {
                  id: dismissSecSpin
                  from: 0
                  to: 60
                  value: Math.round(configManager.dismissTimeoutMs / 1000)
                  textFromValue: function(val) {
                    return val === 0 ? "Never" : val + " s"
                  }
                  valueFromText: function(txt) {
                    if (txt.trim().toLowerCase() === "never") return 0
                    const n = parseInt(txt)
                    return isNaN(n) ? 0 : Math.max(0, Math.min(60, n))
                  }
                  onValueModified: {
                    dismissSlider.value = value
                    settingsWin.saveGeneral()
                  }
                }
              }

              Label {
                text: "Timer pauses automatically while your cursor hovers over the popup bar."
                opacity: 0.7
                font.pointSize: 9
              }
            }
          }

          GroupBox {
            title: "Selection Bounds & Search Engine"
            Layout.fillWidth: true

            GridLayout {
              anchors.fill: parent
              columns: 2
              columnSpacing: 12
              rowSpacing: 8

              Label { text: "Debounce delay (ms):" }
              SpinBox {
                id: debounceSpin
                from: 0
                to: 2000
                stepSize: 20
                value: configManager.debounceMs
                onValueModified: settingsWin.saveGeneral()
              }

              Label { text: "Minimum characters:" }
              SpinBox {
                id: minCharsSpin
                from: 1
                to: 100
                value: configManager.minChars
                onValueModified: settingsWin.saveGeneral()
              }

              Label { text: "Maximum characters:" }
              SpinBox {
                id: maxCharsSpin
                from: 50
                to: 50000
                stepSize: 100
                value: configManager.maxChars
                onValueModified: settingsWin.saveGeneral()
              }

              Label { text: "Search Engine URL:" }
              TextField {
                id: searchUrlField
                Layout.fillWidth: true
                text: configManager.searchEngineUrl
                placeholderText: "https://duckduckgo.com/?q={{QUERY}}"
                onEditingFinished: settingsWin.saveGeneral()
              }

              Label { text: "Presets:" }
              Flow {
                Layout.fillWidth: true
                spacing: 6

                Button {
                  text: "DuckDuckGo"
                  onClicked: {
                    searchUrlField.text = "https://duckduckgo.com/?q={{QUERY}}"
                    settingsWin.saveGeneral()
                  }
                }
                Button {
                  text: "Kagi"
                  onClicked: {
                    searchUrlField.text = "https://kagi.com/search?q={{QUERY}}"
                    settingsWin.saveGeneral()
                  }
                }
                Button {
                  text: "Google"
                  onClicked: {
                    searchUrlField.text = "https://www.google.com/search?q={{QUERY}}"
                    settingsWin.saveGeneral()
                  }
                }
                Button {
                  text: "KDE API Docs"
                  onClicked: {
                    searchUrlField.text = "https://api.kde.org/search.html?query={{QUERY}}"
                    settingsWin.saveGeneral()
                  }
                }
              }
            }
          }
        }
      }

      // Tab 1: Actions (Grouped by category)
      ScrollView {
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
          width: parent.width - 16
          spacing: 12

          Repeater {
            model: [
              { key: "core", title: "Core Actions" },
              { key: "detector", title: "Smart Detectors" },
              { key: "transform", title: "Text Transforms" },
              { key: "custom", title: "Custom & KDE Actions" }
            ]

            delegate: GroupBox {
              id: catBox
              required property var modelData
              title: modelData.title
              Layout.fillWidth: true

              ColumnLayout {
                anchors.fill: parent
                spacing: 6

                Repeater {
                  model: settingsWin.actionsForCategory(catBox.modelData.key)

                  delegate: RowLayout {
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                      Layout.fillWidth: true
                      text: modelData.name + "  (" + modelData.shortLabel + ")"
                      elide: Text.ElideRight
                    }

                    ToolButton {
                      icon.name: "go-up"
                      ToolTip.visible: hovered
                      ToolTip.text: "Move Up"
                      onClicked: configManager.moveAction(modelData.id, -1)
                    }

                    ToolButton {
                      icon.name: "go-down"
                      ToolTip.visible: hovered
                      ToolTip.text: "Move Down"
                      onClicked: configManager.moveAction(modelData.id, 1)
                    }

                    CheckBox {
                      text: "Icon only"
                      checked: Boolean(modelData.iconOnly)
                      onToggled: configManager.setActionIconOnly(modelData.id, checked)
                    }

                    Switch {
                      checked: Boolean(modelData.enabled)
                      onToggled: configManager.setActionEnabled(modelData.id, checked)
                    }
                  }
                }
              }
            }
          }
        }
      }

      // Tab 2: Appearance & Wayland
      ScrollView {
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
          width: parent.width - 16
          spacing: 12

          GroupBox {
            title: "Popup Bar & Wayland Layer"
            Layout.fillWidth: true

            GridLayout {
              anchors.fill: parent
              columns: 2
              columnSpacing: 12
              rowSpacing: 10

              Label { text: "Popup theme:" }
              ComboBox {
                id: themeCombo
                Layout.fillWidth: true
                textRole: "label"
                valueRole: "value"
                model: [
                  { label: "Follow Plasma System Palette", value: "system" },
                  { label: "Breeze Dark", value: "breeze-dark" },
                  { label: "Breeze Light", value: "breeze-light" }
                ]
                currentIndex: Math.max(0, indexOfValue(configManager.popupTheme))
                onActivated: settingsWin.saveWayland()
              }

              Label { text: "LayerShell level:" }
              ComboBox {
                id: layerCombo
                Layout.fillWidth: true
                textRole: "label"
                valueRole: "value"
                model: [
                  { label: "Overlay (above fullscreen & panels)", value: "overlay" },
                  { label: "Top (above normal windows)", value: "top" }
                ]
                currentIndex: Math.max(0, indexOfValue(configManager.layerLevel))
                onActivated: settingsWin.saveWayland()
              }

              Label { text: "Cursor vertical offset (px):" }
              SpinBox {
                id: offsetSpin
                from: 0
                to: 120
                value: configManager.cursorOffsetY
                onValueModified: settingsWin.saveWayland()
              }

              Label { text: "Paste-back backend:" }
              ComboBox {
                id: backendCombo
                Layout.fillWidth: true
                textRole: "label"
                valueRole: "value"
                model: [
                  { label: "libei + RemoteDesktop Portal (native Wayland)", value: "libei" },
                  { label: "ydotool (uinput key injection)", value: "ydotool" },
                  { label: "Clipboard only (manual Ctrl+V)", value: "wlcopy" }
                ]
                currentIndex: Math.max(0, indexOfValue(configManager.pasteBackend))
                onActivated: settingsWin.saveWayland()
              }
            }
          }
        }
      }

      // Tab 3: Exclusions
      ColumnLayout {
        spacing: 10

        Label {
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          text: "Auto-popup is suppressed in windows matching these KWin resourceClass identifiers (global shortcut still works)."
        }

        RowLayout {
          Layout.fillWidth: true
          spacing: 8

          TextField {
            id: newExcludeField
            Layout.fillWidth: true
            placeholderText: "e.g. org.kde.konsole or org.keepassxc.KeePassXC"
            onAccepted: addExcludeBtn.clicked()
          }

          Button {
            id: addExcludeBtn
            text: "Add"
            icon.name: "list-add"
            onClicked: {
              if (configManager.addExcludedWindowClass(newExcludeField.text)) {
                newExcludeField.text = ""
              }
            }
          }
        }

        ListView {
          Layout.fillWidth: true
          Layout.fillHeight: true
          clip: true
          model: configManager.excludedWindowClasses
          spacing: 4

          delegate: RowLayout {
            required property string modelData
            width: ListView.view.width
            spacing: 8

            Label {
              Layout.fillWidth: true
              text: modelData
            }

            Button {
              text: "Remove"
              icon.name: "list-remove"
              onClicked: configManager.removeExcludedWindowClass(modelData)
            }
          }
        }
      }
    }

    RowLayout {
      Layout.fillWidth: true

      Label {
        Layout.fillWidth: true
        text: "Config: " + configManager.activeConfigPath
        opacity: 0.65
        font.pointSize: 8
        elide: Text.ElideMiddle
      }

      Button {
        text: "Close"
        onClicked: settingsWin.hide()
      }
    }
  }
}

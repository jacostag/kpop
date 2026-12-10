import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ApplicationWindow {
  id: settingsWin
  title: "KPop Settings"
  width: 780
  height: 580
  minimumWidth: 660
  minimumHeight: 480
  visible: false

  Kirigami.Theme.colorSet: Kirigami.Theme.Window
  color: Kirigami.Theme.backgroundColor

  readonly property color dividerColor: Qt.rgba(
    Kirigami.Theme.textColor.r,
    Kirigami.Theme.textColor.g,
    Kirigami.Theme.textColor.b,
    0.16
  )
  readonly property color cardBgColor: Kirigami.Theme.alternateBackgroundColor
  readonly property color subtleTextColor: Qt.rgba(
    Kirigami.Theme.textColor.r,
    Kirigami.Theme.textColor.g,
    Kirigami.Theme.textColor.b,
    0.68
  )

  property int currentSection: 0
  property string activeColorTarget: ""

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

  function saveColors() {
    configManager.saveCustomColors(
      bgHexField.text,
      borderHexField.text,
      textHexField.text,
      hoverHexField.text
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

  ColorDialog {
    id: colorPicker
    title: "Choose Popup Color"
    onAccepted: {
      const hex = selectedColor.toString().toUpperCase()
      if (settingsWin.activeColorTarget === "bg") bgHexField.text = hex
      else if (settingsWin.activeColorTarget === "border") borderHexField.text = hex
      else if (settingsWin.activeColorTarget === "text") textHexField.text = hex
      else if (settingsWin.activeColorTarget === "hover") hoverHexField.text = hex
      settingsWin.saveColors()
    }
  }

  component SettingsCard: Rectangle {
    default property alias content: innerCol.data
    property string heading: ""
    Layout.fillWidth: true
    radius: 8
    color: settingsWin.cardBgColor
    border.width: 1
    border.color: settingsWin.dividerColor
    implicitHeight: innerCol.implicitHeight + 24

    ColumnLayout {
      id: innerCol
      anchors.fill: parent
      anchors.margins: 12
      spacing: 10

      Label {
        visible: heading.length > 0
        text: heading
        font.bold: true
        font.pointSize: 10
        color: Kirigami.Theme.textColor
      }
    }
  }

  RowLayout {
    anchors.fill: parent
    spacing: 0

    // Left Navigation Sidebar
    Rectangle {
      Layout.preferredWidth: 204
      Layout.fillHeight: true
      color: Kirigami.Theme.alternateBackgroundColor

      ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 4

        RowLayout {
          Layout.fillWidth: true
          Layout.bottomMargin: 8
          Layout.leftMargin: 6
          spacing: 8

          Kirigami.Icon {
            source: "edit-select-text"
            implicitWidth: 22
            implicitHeight: 22
          }

          ColumnLayout {
            spacing: 0
            Label {
              text: "KPop"
              font.bold: true
              font.pointSize: 11
              color: Kirigami.Theme.textColor
            }
            Label {
              text: "Plasma 6 Wayland"
              font.pointSize: 8
              color: settingsWin.subtleTextColor
            }
          }
        }

        Repeater {
          model: [
            { title: "General & Trigger", icon: "configure" },
            { title: "Actions", icon: "view-list-icons" },
            { title: "Appearance & Wayland", icon: "preferences-desktop-color" },
            { title: "Exclusions", icon: "window-close" }
          ]

          delegate: ItemDelegate {
            id: navItem
            required property var modelData
            required property int index
            Layout.fillWidth: true
            highlighted: settingsWin.currentSection === index
            padding: 8
            onClicked: settingsWin.currentSection = index

            background: Rectangle {
              radius: 6
              color: navItem.highlighted
                ? Kirigami.Theme.highlightColor
                : navItem.hovered
                ? Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.08)
                : "transparent"
            }

            contentItem: RowLayout {
              spacing: 10

              Kirigami.Icon {
                source: navItem.modelData.icon
                isMask: true
                color: navItem.highlighted ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                implicitWidth: 16
                implicitHeight: 16
              }

              Label {
                Layout.fillWidth: true
                text: navItem.modelData.title
                color: navItem.highlighted ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                font.weight: navItem.highlighted ? Font.DemiBold : Font.Normal
                elide: Text.ElideRight
              }
            }
          }
        }

        Item { Layout.fillHeight: true }

        Label {
          Layout.fillWidth: true
          Layout.leftMargin: 6
          text: configManager.autoPopupEnabled ? "Status: Active" : "Status: Paused"
          font.pointSize: 8
          color: settingsWin.subtleTextColor
        }
      }
    }

    // Subtle Vertical Divider
    Rectangle {
      Layout.preferredWidth: 1
      Layout.fillHeight: true
      color: settingsWin.dividerColor
    }

    // Right Content Pane
    ColumnLayout {
      Layout.fillWidth: true
      Layout.fillHeight: true
      spacing: 0

      StackLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        currentIndex: settingsWin.currentSection

        // Section 0: General & Trigger
        ScrollView {
          clip: true
          contentWidth: availableWidth

          ColumnLayout {
            width: parent.width - 24
            x: 12
            y: 12
            spacing: 12

            SettingsCard {
              heading: "Startup & Activation"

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

            SettingsCard {
              heading: "Auto-Dismiss Timer"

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
                color: settingsWin.subtleTextColor
                font.pointSize: 8
              }
            }

            SettingsCard {
              heading: "Selection Bounds & Search Engine"

              GridLayout {
                Layout.fillWidth: true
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

            Item { implicitHeight: 12 }
          }
        }

        // Section 1: Actions
        ScrollView {
          clip: true
          contentWidth: availableWidth

          ColumnLayout {
            width: parent.width - 24
            x: 12
            y: 12
            spacing: 12

            Repeater {
              model: [
                { key: "core", title: "Core Actions" },
                { key: "detector", title: "Smart Detectors" },
                { key: "transform", title: "Text Transforms" },
                { key: "custom", title: "Custom & KDE Actions" }
              ]

              delegate: SettingsCard {
                id: catCard
                required property var modelData
                heading: modelData.title

                Repeater {
                  model: settingsWin.actionsForCategory(catCard.modelData.key)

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

            Item { implicitHeight: 12 }
          }
        }

        // Section 2: Appearance & Wayland
        ScrollView {
          clip: true
          contentWidth: availableWidth

          ColumnLayout {
            width: parent.width - 24
            x: 12
            y: 12
            spacing: 12

            SettingsCard {
              heading: "Popup Bar & Wayland Layer"

              GridLayout {
                Layout.fillWidth: true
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
                    { label: "Breeze Light", value: "breeze-light" },
                    { label: "Custom Colors", value: "custom" }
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

            SettingsCard {
              heading: "Custom Popup Colors"
              visible: themeCombo.currentValue === "custom"

              GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 10
                rowSpacing: 8

                Label { text: "Background:" }
                Button {
                  implicitWidth: 34
                  implicitHeight: 26
                  background: Rectangle {
                    radius: 5
                    color: configManager.customBgColor
                    border.width: 1
                    border.color: settingsWin.dividerColor
                  }
                  onClicked: {
                    settingsWin.activeColorTarget = "bg"
                    colorPicker.selectedColor = configManager.customBgColor
                    colorPicker.open()
                  }
                }
                TextField {
                  id: bgHexField
                  Layout.fillWidth: true
                  text: configManager.customBgColor
                  placeholderText: "#1B1E20"
                  onEditingFinished: settingsWin.saveColors()
                }

                Label { text: "Border:" }
                Button {
                  implicitWidth: 34
                  implicitHeight: 26
                  background: Rectangle {
                    radius: 5
                    color: configManager.customBorderColor
                    border.width: 1
                    border.color: settingsWin.dividerColor
                  }
                  onClicked: {
                    settingsWin.activeColorTarget = "border"
                    colorPicker.selectedColor = configManager.customBorderColor
                    colorPicker.open()
                  }
                }
                TextField {
                  id: borderHexField
                  Layout.fillWidth: true
                  text: configManager.customBorderColor
                  placeholderText: "#31363B"
                  onEditingFinished: settingsWin.saveColors()
                }

                Label { text: "Text & Icons:" }
                Button {
                  implicitWidth: 34
                  implicitHeight: 26
                  background: Rectangle {
                    radius: 5
                    color: configManager.customTextColor
                    border.width: 1
                    border.color: settingsWin.dividerColor
                  }
                  onClicked: {
                    settingsWin.activeColorTarget = "text"
                    colorPicker.selectedColor = configManager.customTextColor
                    colorPicker.open()
                  }
                }
                TextField {
                  id: textHexField
                  Layout.fillWidth: true
                  text: configManager.customTextColor
                  placeholderText: "#EFF0F1"
                  onEditingFinished: settingsWin.saveColors()
                }

                Label { text: "Hover Accent:" }
                Button {
                  implicitWidth: 34
                  implicitHeight: 26
                  background: Rectangle {
                    radius: 5
                    color: configManager.customHoverColor
                    border.width: 1
                    border.color: settingsWin.dividerColor
                  }
                  onClicked: {
                    settingsWin.activeColorTarget = "hover"
                    colorPicker.selectedColor = configManager.customHoverColor
                    colorPicker.open()
                  }
                }
                TextField {
                  id: hoverHexField
                  Layout.fillWidth: true
                  text: configManager.customHoverColor
                  placeholderText: "#1D99F3"
                  onEditingFinished: settingsWin.saveColors()
                }
              }

              RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                  text: "Reset to Breeze"
                  onClicked: configManager.resetCustomColors()
                }
              }
            }

            SettingsCard {
              id: previewCard
              heading: "Live Preview"

              property color previewBg: configManager.popupTheme === "custom"
                ? configManager.customBgColor
                : configManager.popupTheme === "breeze-light"
                ? "#FCFCFC"
                : configManager.popupTheme === "breeze-dark"
                ? "#1B1E20"
                : Kirigami.Theme.backgroundColor
              property color previewBorder: configManager.popupTheme === "custom"
                ? configManager.customBorderColor
                : configManager.popupTheme === "breeze-light"
                ? "#D5DAE0"
                : configManager.popupTheme === "breeze-dark"
                ? "#31363B"
                : settingsWin.dividerColor
              property color previewText: configManager.popupTheme === "custom"
                ? configManager.customTextColor
                : configManager.popupTheme === "breeze-light"
                ? "#232629"
                : configManager.popupTheme === "breeze-dark"
                ? "#EFF0F1"
                : Kirigami.Theme.textColor
              property color previewHover: configManager.popupTheme === "custom"
                ? configManager.customHoverColor
                : "#1D99F3"

              Item {
                Layout.fillWidth: true
                implicitHeight: 56

                Rectangle {
                  anchors.centerIn: parent
                  radius: 10
                  color: previewCard.previewBg
                  border.width: 1
                  border.color: previewCard.previewBorder
                  implicitWidth: previewRow.implicitWidth + 12
                  implicitHeight: previewRow.implicitHeight + 10

                  RowLayout {
                    id: previewRow
                    anchors.centerIn: parent
                    spacing: 2

                    Repeater {
                      model: [
                        { icon: "edit-cut", label: "", iconOnly: true },
                        { icon: "edit-copy", label: "", iconOnly: true },
                        { icon: "edit-paste", label: "", iconOnly: true },
                        { icon: "", label: "Search", iconOnly: false },
                        { icon: "", label: "UPPER", iconOnly: false }
                      ]

                      delegate: Button {
                        id: prevBtn
                        required property var modelData
                        flat: true
                        padding: 6
                        leftPadding: modelData.iconOnly ? 8 : 10
                        rightPadding: modelData.iconOnly ? 8 : 10

                        contentItem: Item {
                          implicitWidth: prevBtn.modelData.iconOnly ? prevIcon.implicitWidth : prevTxt.implicitWidth
                          implicitHeight: Math.max(prevIcon.implicitHeight, prevTxt.implicitHeight)

                          Kirigami.Icon {
                            id: prevIcon
                            anchors.centerIn: parent
                            visible: prevBtn.modelData.iconOnly
                            source: prevBtn.modelData.icon
                            isMask: true
                            color: prevBtn.hovered ? "#FFFFFF" : previewCard.previewText
                            implicitWidth: 16
                            implicitHeight: 16
                          }

                          Text {
                            id: prevTxt
                            anchors.centerIn: parent
                            visible: !prevBtn.modelData.iconOnly
                            text: prevBtn.modelData.label
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: prevBtn.hovered ? "#FFFFFF" : previewCard.previewText
                          }
                        }

                        background: Rectangle {
                          radius: 7
                          color: prevBtn.hovered ? previewCard.previewHover : "transparent"
                        }
                      }
                    }
                  }
                }
              }
            }

            Item { implicitHeight: 12 }
          }
        }

        // Section 3: Exclusions
        ColumnLayout {
          Layout.margins: 12
          spacing: 12

          SettingsCard {
            heading: "Excluded Applications"
            Layout.fillHeight: true

            Label {
              Layout.fillWidth: true
              wrapMode: Text.WordWrap
              color: settingsWin.subtleTextColor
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
      }

      // Footer Divider + Bar
      Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: settingsWin.dividerColor
      }

      RowLayout {
        Layout.fillWidth: true
        Layout.margins: 10
        spacing: 10

        Label {
          Layout.fillWidth: true
          text: "Config: " + configManager.activeConfigPath
          color: settingsWin.subtleTextColor
          font.pointSize: 8
          elide: Text.ElideMiddle
        }

        Button {
          text: "Close"
          icon.name: "dialog-close"
          onClicked: settingsWin.hide()
        }
      }
    }
  }
}

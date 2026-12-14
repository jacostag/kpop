import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ApplicationWindow {
  id: settingsWin
  title: "KPop Settings"
  width: 820
  height: 610
  minimumWidth: 680
  minimumHeight: 500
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
  property bool recordingShortcut: false

  function tintHex(c) {
    const r = Math.round(c.r * 255).toString(16).padStart(2, "0")
    const g = Math.round(c.g * 255).toString(16).padStart(2, "0")
    const b = Math.round(c.b * 255).toString(16).padStart(2, "0")
    return r + g + b
  }

  function isBundledIcon(name) {
    return typeof name === "string" && name.indexOf("kpop:") === 0
  }

  function bundledIconUrl(name, c) {
    const key = name.indexOf("kpop:") === 0 ? name.slice(5) : name
    return "image://kpop-icon/" + key + "/" + tintHex(c)
  }

  function openAddActionDialog() {
    addActionDialog.editingActionId = ""
    customNameField.text = ""
    customLabelField.text = ""
    customKindCombo.currentIndex = 0
    customPayloadField.text = ""
    customRegexField.text = ""
    customOutputCombo.currentIndex = 0
    customIconOnlyCheck.checked = false
    addActionDialog.open()
  }

  function openEditActionDialog(action) {
    addActionDialog.editingActionId = action.id || ""
    customNameField.text = action.name || ""
    customLabelField.text = action.shortLabel || ""
    const kindIdx = customKindCombo.indexOfValue(action.executionKind || "shell")
    customKindCombo.currentIndex = kindIdx >= 0 ? kindIdx : 0
    customPayloadField.text = action.payload || ""
    customRegexField.text = action.matchRegex || ""
    const outIdx = customOutputCombo.indexOfValue(action.outputBehavior || "copy")
    customOutputCombo.currentIndex = outIdx >= 0 ? outIdx : 0
    customIconOnlyCheck.checked = Boolean(action.iconOnly)
    addActionDialog.open()
  }

  onClosing: function(close) {
    close.accepted = false
    settingsWin.recordingShortcut = false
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
      searchUrlField.text,
      triggerModeCombo.currentValue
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

  function filteredApps(query) {
    const q = (query || "").trim().toLowerCase()
    const out = []
    const seen = {}

    const recent = selectionMonitor.recentWindowClasses
    for (let i = 0; i < recent.length; ++i) {
      const cls = recent[i]
      const key = cls.toLowerCase()
      if (seen[key]) continue
      if (q.length === 0 || key.indexOf(q) !== -1) {
        seen[key] = true
        out.push({ name: cls, resourceClass: cls, icon: "window", source: "Recent" })
      }
    }

    const installed = configManager.installedAppsModel
    for (let j = 0; j < installed.length; ++j) {
      const app = installed[j]
      const key = app.resourceClass.toLowerCase()
      if (seen[key]) continue
      if (q.length === 0
          || app.name.toLowerCase().indexOf(q) !== -1
          || key.indexOf(q) !== -1) {
        seen[key] = true
        out.push({
          name: app.name,
          resourceClass: app.resourceClass,
          icon: app.icon,
          source: "App"
        })
      }
      if (out.length >= 40) break
    }
    return out
  }

  function keyEventToSequence(event) {
    const key = event.key
    if (key === Qt.Key_Control || key === Qt.Key_Shift || key === Qt.Key_Alt
        || key === Qt.Key_Meta || key === Qt.Key_Super_L || key === Qt.Key_Super_R) {
      return ""
    }
    const parts = []
    if (event.modifiers & Qt.MetaModifier) parts.push("Meta")
    if (event.modifiers & Qt.ControlModifier) parts.push("Ctrl")
    if (event.modifiers & Qt.AltModifier) parts.push("Alt")
    if (event.modifiers & Qt.ShiftModifier) parts.push("Shift")

    let keyName = ""
    if (key === Qt.Key_Space) keyName = "Space"
    else if (key === Qt.Key_Return || key === Qt.Key_Enter) keyName = "Return"
    else if (key === Qt.Key_Tab) keyName = "Tab"
    else if (key >= Qt.Key_F1 && key <= Qt.Key_F12) keyName = "F" + (key - Qt.Key_F1 + 1)
    else if (key >= Qt.Key_A && key <= Qt.Key_Z) keyName = String.fromCharCode(key)
    else if (key >= Qt.Key_0 && key <= Qt.Key_9) keyName = String.fromCharCode(key)
    else if (event.text && event.text.trim().length === 1) keyName = event.text.trim().toUpperCase()

    if (!keyName || parts.length === 0) {
      return ""
    }
    parts.push(keyName)
    return parts.join("+")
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

  Dialog {
    id: addActionDialog
    property string editingActionId: ""
    title: editingActionId.length > 0 ? "Edit Custom Action" : "Add Custom Action"
    modal: true
    anchors.centerIn: parent
    width: 480
    standardButtons: Dialog.Ok | Dialog.Cancel

    onAccepted: {
      if (editingActionId.length > 0) {
        configManager.updateCustomAction(
          editingActionId,
          customNameField.text,
          customLabelField.text,
          customKindCombo.currentValue,
          customPayloadField.text,
          customRegexField.text,
          customOutputCombo.currentValue,
          customIconOnlyCheck.checked
        )
      } else {
        configManager.addCustomAction(
          customNameField.text,
          customLabelField.text,
          customKindCombo.currentValue,
          customPayloadField.text,
          customRegexField.text,
          customOutputCombo.currentValue,
          customIconOnlyCheck.checked
        )
      }
      editingActionId = ""
      customNameField.text = ""
      customLabelField.text = ""
      customPayloadField.text = ""
      customRegexField.text = ""
      customIconOnlyCheck.checked = false
    }

    ColumnLayout {
      width: parent.width
      spacing: 8

      GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 10
        rowSpacing: 8

        Label { text: "Name:" }
        TextField {
          id: customNameField
          Layout.fillWidth: true
          placeholderText: "e.g. Translate Selection"
        }

        Label { text: "Short Label:" }
        TextField {
          id: customLabelField
          Layout.fillWidth: true
          placeholderText: "e.g. Translate"
        }

        Label { text: "Kind:" }
        ComboBox {
          id: customKindCombo
          Layout.fillWidth: true
          textRole: "label"
          valueRole: "value"
          model: [
            { label: "Shell Command ($KPOP_TEXT)", value: "shell" },
            { label: "Open URL ({{QUERY}} / {{TEXT}})", value: "url" },
            { label: "KRunner / D-Bus", value: "krunner" }
          ]
        }

        Label { text: "Payload:" }
        TextField {
          id: customPayloadField
          Layout.fillWidth: true
          placeholderText: "Command or URL template"
        }

        Label { text: "Match Regex (optional):" }
        TextField {
          id: customRegexField
          Layout.fillWidth: true
          placeholderText: "Leave empty to show for all text"
        }

        Label { text: "Output Behavior:" }
        ComboBox {
          id: customOutputCombo
          Layout.fillWidth: true
          textRole: "label"
          valueRole: "value"
          model: [
            { label: "Copy stdout to clipboard", value: "copy" },
            { label: "Replace selection (paste back)", value: "replace" },
            { label: "Show Plasma notification", value: "notify" },
            { label: "Open / fire and forget", value: "open" }
          ]
        }
      }

      CheckBox {
        id: customIconOnlyCheck
        text: "Show as icon only in popup bar"
      }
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

          Image {
            source: "qrc:/qt/qml/org/kde/kpop/qml/icons/org.kde.kpop.svg"
            Layout.preferredWidth: 26
            Layout.preferredHeight: 26
            sourceSize.width: 64
            sourceSize.height: 64
            smooth: true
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
            { title: "General", icon: "configure" },
            { title: "Actions", icon: "view-list-icons" },
            { title: "Appearance", icon: "preferences-desktop-color" },
            { title: "Rules", icon: "view-filter" }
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
              heading: "Startup & Trigger Mode"

              Switch {
                id: autoPopupSwitch
                text: "Enable KPop automatic triggers"
                checked: configManager.autoPopupEnabled
                onToggled: settingsWin.saveGeneral()
              }

              RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label { text: "Trigger mode:" }
                ComboBox {
                  id: triggerModeCombo
                  Layout.fillWidth: true
                  textRole: "label"
                  valueRole: "value"
                  model: [
                    { label: "Text Highlight (Primary Selection)", value: "selection" },
                    { label: "Copy Only (Ctrl+C)", value: "copy" },
                    { label: "Both (Highlight + Copy)", value: "both" },
                    { label: "Mouse Shake", value: "shake" },
                    { label: "Shortcut Only (Manual)", value: "manual" }
                  ]
                  currentIndex: Math.max(0, indexOfValue(configManager.triggerMode))
                  onActivated: settingsWin.saveGeneral()
                }
              }

              Switch {
                id: shakeToggle
                visible: triggerModeCombo.currentValue !== "shake"
                text: "Also trigger by shaking the mouse"
                checked: configManager.shakeToTrigger
                onToggled: configManager.saveShakeSettings(checked, shakeSensCombo.currentValue)
              }

              RowLayout {
                Layout.fillWidth: true
                spacing: 12
                visible: triggerModeCombo.currentValue === "shake" || shakeToggle.checked

                Label { text: "Shake sensitivity:" }
                ComboBox {
                  id: shakeSensCombo
                  Layout.fillWidth: true
                  textRole: "label"
                  valueRole: "value"
                  model: [
                    { label: "Low (wider, vigorous shake)", value: "low" },
                    { label: "Medium (balanced)", value: "medium" },
                    { label: "High (quick, light shake)", value: "high" }
                  ]
                  currentIndex: Math.max(0, indexOfValue(configManager.shakeSensitivity))
                  onActivated: configManager.saveShakeSettings(shakeToggle.checked, currentValue)
                }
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
              heading: "Global Shortcut Trigger"

              Switch {
                id: shortcutSwitch
                text: "Enable global shortcut to summon KPop bar"
                checked: configManager.shortcutEnabled
                onToggled: configManager.saveShortcutSettings(checked, configManager.shortcutFallback)
              }

              RowLayout {
                Layout.fillWidth: true
                spacing: 10
                enabled: shortcutSwitch.checked

                Label { text: "Shortcut:" }

                Button {
                  id: shortcutRecordBtn
                  Layout.preferredWidth: 210
                  text: settingsWin.recordingShortcut
                    ? "Press key combo… (Esc cancels)"
                    : configManager.shortcutFallback
                  highlighted: settingsWin.recordingShortcut
                  onClicked: {
                    settingsWin.recordingShortcut = !settingsWin.recordingShortcut
                    if (settingsWin.recordingShortcut) {
                      shortcutRecordBtn.forceActiveFocus()
                    }
                  }
                  Keys.onPressed: function(event) {
                    if (!settingsWin.recordingShortcut) return
                    event.accepted = true
                    if (event.key === Qt.Key_Escape) {
                      settingsWin.recordingShortcut = false
                      return
                    }
                    const seq = settingsWin.keyEventToSequence(event)
                    if (seq.length > 0) {
                      settingsWin.recordingShortcut = false
                      configManager.saveShortcutSettings(shortcutSwitch.checked, seq)
                    }
                  }
                }

                Button {
                  text: "Reset"
                  onClicked: {
                    settingsWin.recordingShortcut = false
                    configManager.saveShortcutSettings(shortcutSwitch.checked, "Meta+Shift+Space")
                  }
                }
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

            RowLayout {
              Layout.fillWidth: true
              spacing: 8

              Label {
                Layout.fillWidth: true
                text: "Enable, reorder, or create custom actions stored as individual JSON files."
                color: settingsWin.subtleTextColor
                wrapMode: Text.WordWrap
              }

              Button {
                text: "Open Folder"
                icon.name: "folder-open"
                ToolTip.visible: hovered
                ToolTip.text: configManager.customActionsDir
                onClicked: configManager.openCustomActionsFolder()
              }

              Button {
                text: "Add Custom Action"
                icon.name: "list-add"
                onClicked: settingsWin.openAddActionDialog()
              }
            }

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
                    spacing: 6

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

                    ToolButton {
                      visible: catCard.modelData.key === "custom"
                      icon.name: "document-edit"
                      ToolTip.visible: hovered
                      ToolTip.text: "Edit Custom Action"
                      onClicked: settingsWin.openEditActionDialog(modelData)
                    }

                    ToolButton {
                      visible: catCard.modelData.key === "custom"
                      icon.name: "edit-delete"
                      ToolTip.visible: hovered
                      ToolTip.text: "Delete Custom Action"
                      onClicked: configManager.removeCustomAction(modelData.id)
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
              heading: "Popup Bar"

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
                        { icon: "kpop:markdown", label: "", iconOnly: true },
                        { icon: "kpop:count", label: "", iconOnly: true },
                        { icon: "", label: "Search", iconOnly: false }
                      ]

                      delegate: Button {
                        id: prevBtn
                        required property var modelData
                        flat: true
                        padding: 6
                        leftPadding: modelData.iconOnly ? 8 : 10
                        rightPadding: modelData.iconOnly ? 8 : 10

                        contentItem: Item {
                          implicitWidth: prevBtn.modelData.iconOnly ? 16 : prevTxt.implicitWidth
                          implicitHeight: Math.max(16, prevTxt.implicitHeight)

                          Kirigami.Icon {
                            id: prevIcon
                            anchors.centerIn: parent
                            visible: prevBtn.modelData.iconOnly && !settingsWin.isBundledIcon(prevBtn.modelData.icon)
                            source: settingsWin.isBundledIcon(prevBtn.modelData.icon) ? "" : prevBtn.modelData.icon
                            isMask: true
                            color: prevBtn.hovered ? "#FFFFFF" : previewCard.previewText
                            implicitWidth: 16
                            implicitHeight: 16
                          }

                          Image {
                            id: prevBundledIcon
                            anchors.centerIn: parent
                            visible: prevBtn.modelData.iconOnly && settingsWin.isBundledIcon(prevBtn.modelData.icon)
                            source: settingsWin.isBundledIcon(prevBtn.modelData.icon)
                              ? settingsWin.bundledIconUrl(prevBtn.modelData.icon, prevBtn.hovered ? Qt.color("#FFFFFF") : previewCard.previewText)
                              : ""
                            width: 16
                            height: 16
                            sourceSize.width: 32
                            sourceSize.height: 32
                            smooth: true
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

                    Rectangle {
                      Layout.preferredWidth: 1
                      Layout.preferredHeight: 18
                      Layout.leftMargin: 2
                      Layout.rightMargin: 2
                      color: previewCard.previewBorder
                      opacity: 0.7
                    }

                    Button {
                      id: prevDotsBtn
                      flat: true
                      padding: 6
                      leftPadding: 6
                      rightPadding: 6

                      contentItem: Item {
                        implicitWidth: 16
                        implicitHeight: 16

                        Image {
                          id: prevDotsIcon
                          anchors.centerIn: parent
                          source: settingsWin.bundledIconUrl("dots-vertical", prevDotsBtn.hovered ? Qt.color("#FFFFFF") : previewCard.previewText)
                          width: 16
                          height: 16
                          sourceSize.width: 32
                          sourceSize.height: 32
                          smooth: true
                        }
                      }

                      background: Rectangle {
                        radius: 7
                        color: prevDotsBtn.hovered ? previewCard.previewHover : "transparent"
                      }
                    }
                  }
                }
              }
            }

            Item { implicitHeight: 12 }
          }
        }

        // Section 3: Rules (Allow List + Exclusion List + Easy App Selector)
        ScrollView {
          clip: true
          contentWidth: availableWidth

          ColumnLayout {
            width: parent.width - 24
            x: 12
            y: 12
            spacing: 12

            SettingsCard {
              heading: "App Selector"

              TextField {
                id: appSearchField
                Layout.fillWidth: true
                placeholderText: "Search installed apps or recently focused KWin windows…"
              }

              ListView {
                Layout.fillWidth: true
                implicitHeight: 160
                clip: true
                model: settingsWin.filteredApps(appSearchField.text)
                spacing: 4

                delegate: RowLayout {
                  required property var modelData
                  width: ListView.view.width
                  spacing: 8

                  Kirigami.Icon {
                    source: modelData.icon
                    implicitWidth: 18
                    implicitHeight: 18
                  }

                  Label {
                    Layout.fillWidth: true
                    text: modelData.name + "  [" + modelData.resourceClass + "]"
                    elide: Text.ElideRight
                  }

                  Label {
                    text: modelData.source
                    font.pointSize: 8
                    color: settingsWin.subtleTextColor
                  }

                  Button {
                    text: "+ Allow"
                    onClicked: configManager.addAllowedWindowClass(modelData.resourceClass)
                  }

                  Button {
                    text: "+ Exclude"
                    onClicked: configManager.addExcludedWindowClass(modelData.resourceClass)
                  }
                }
              }

              RowLayout {
                Layout.fillWidth: true
                spacing: 8

                TextField {
                  id: manualClassField
                  Layout.fillWidth: true
                  placeholderText: "Or type a KWin resourceClass manually (e.g. org.kde.kate)"
                }

                Button {
                  text: "+ Allow"
                  onClicked: {
                    if (configManager.addAllowedWindowClass(manualClassField.text)) {
                      manualClassField.text = ""
                    }
                  }
                }

                Button {
                  text: "+ Exclude"
                  onClicked: {
                    if (configManager.addExcludedWindowClass(manualClassField.text)) {
                      manualClassField.text = ""
                    }
                  }
                }
              }
            }

            SettingsCard {
              heading: "Allow List (Only Run in These Apps)"

              Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: settingsWin.subtleTextColor
                font.pointSize: 8
                text: configManager.allowedWindowClasses.length === 0
                  ? "Empty — KPop currently runs in all apps except those in the Exclusion List."
                  : "Active — KPop will ONLY auto-popup in the apps listed below (minus exclusions)."
              }

              Repeater {
                model: configManager.allowedWindowClasses

                delegate: RowLayout {
                  required property string modelData
                  Layout.fillWidth: true
                  spacing: 8

                  Label {
                    Layout.fillWidth: true
                    text: modelData
                  }

                  Button {
                    text: "Remove"
                    icon.name: "list-remove"
                    onClicked: configManager.removeAllowedWindowClass(modelData)
                  }
                }
              }
            }

            SettingsCard {
              heading: "Exclusion List (Never Run in These Apps)"

              Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: settingsWin.subtleTextColor
                font.pointSize: 8
                text: "Auto-popup is always suppressed in these apps (global shortcut still works)."
              }

              Repeater {
                model: configManager.excludedWindowClasses

                delegate: RowLayout {
                  required property string modelData
                  Layout.fillWidth: true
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

            Item { implicitHeight: 12 }
          }
        }
      }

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

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
  id: settingsWin
  title: "KPop Settings"
  width: 860
  height: 640
  minimumWidth: 680
  minimumHeight: 500
  visible: false

  pageStack.globalToolBar.style: Kirigami.ApplicationHeaderStyle.ToolBar
  pageStack.globalToolBar.showNavigationButtons: Kirigami.ApplicationHeaderStyle.NoNavigationButtons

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

  function indexForValue(modelList, val) {
    for (let i = 0; i < modelList.length; ++i) {
      if (modelList[i].value === val) return i
    }
    return 0
  }

  function pageForSection(idx) {
    if (idx === 1) return actionsPageComponent
    if (idx === 2) return appearancePageComponent
    if (idx === 3) return rulesPageComponent
    return generalPageComponent
  }

  onCurrentSectionChanged: {
    recordingShortcut = false
    if (pageStack.depth > 0) {
      pageStack.replace(pageForSection(currentSection))
    }
  }

  function openAddActionDialog() {
    addActionDialog.editingActionId = ""
    customNameField.text = ""
    customLabelField.text = ""
    customKindCombo.currentIndex = 0
    customIconCombo.currentIndex = 0
    customPayloadField.text = ""
    customRegexField.text = ""
    customOutputCombo.currentIndex = 0
    customIconOnlyCheck.checked = false
    testSampleField.text = ""
    testResultBanner.visible = false
    addActionDialog.open()
  }

  function openEditActionDialog(action) {
    addActionDialog.editingActionId = action.id || ""
    customNameField.text = action.name || ""
    customLabelField.text = action.shortLabel || ""
    customKindCombo.currentIndex = settingsWin.indexForValue(customKindCombo.model, action.executionKind || "shell")
    customIconCombo.currentIndex = settingsWin.indexForValue(customIconCombo.model, action.iconKey || "command")
    customPayloadField.text = action.payload || ""
    customRegexField.text = action.matchRegex || ""
    customOutputCombo.currentIndex = settingsWin.indexForValue(customOutputCombo.model, action.outputBehavior || "copy")
    customIconOnlyCheck.checked = Boolean(action.iconOnly)
    testSampleField.text = ""
    testResultBanner.visible = false
    addActionDialog.open()
  }

  function applyActionPreset(name, label, kind, iconKey, payload, regex, output) {
    customNameField.text = name
    customLabelField.text = label
    customKindCombo.currentIndex = settingsWin.indexForValue(customKindCombo.model, kind)
    customIconCombo.currentIndex = settingsWin.indexForValue(customIconCombo.model, iconKey)
    customPayloadField.text = payload
    customRegexField.text = regex
    customOutputCombo.currentIndex = settingsWin.indexForValue(customOutputCombo.model, output)
    testResultBanner.visible = false
  }

  function enabledPreviewActions() {
    const out = []
    const all = configManager.allActionsModel
    for (let i = 0; i < all.length && out.length < 7; ++i) {
      if (all[i].enabled) {
        out.push({
          icon: all[i].iconName || "",
          label: all[i].shortLabel || all[i].name,
          iconOnly: Boolean(all[i].iconOnly)
        })
      }
    }
    return out
  }

  onClosing: {
    settingsWin.recordingShortcut = false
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

    const recent = (typeof recentWindowClasses !== "undefined" && recentWindowClasses)
      ? recentWindowClasses
      : []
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
      const bg = settingsWin.activeColorTarget === "bg" ? hex : configManager.customBgColor
      const border = settingsWin.activeColorTarget === "border" ? hex : configManager.customBorderColor
      const text = settingsWin.activeColorTarget === "text" ? hex : configManager.customTextColor
      const hover = settingsWin.activeColorTarget === "hover" ? hex : configManager.customHoverColor
      configManager.saveCustomColors(bg, border, text, hover)
    }
  }

  Kirigami.Dialog {
    id: deleteActionDialog
    property string targetActionId: ""
    property string targetActionName: ""
    title: "Delete Custom Action"
    preferredWidth: Kirigami.Units.gridUnit * 22
    padding: Kirigami.Units.largeSpacing
    standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel

    onAccepted: {
      if (targetActionId.length > 0) {
        configManager.removeCustomAction(targetActionId)
      }
      targetActionId = ""
      targetActionName = ""
    }

    QQC2.Label {
      wrapMode: Text.WordWrap
      text: "Delete \"" + deleteActionDialog.targetActionName + "\" and remove its JSON file?"
    }
  }

  Kirigami.Dialog {
    id: addActionDialog
    property string editingActionId: ""
    title: editingActionId.length > 0 ? "Edit Custom Action" : "Add Custom Action"
    preferredWidth: Kirigami.Units.gridUnit * 32
    padding: Kirigami.Units.largeSpacing
    standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel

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
          customIconOnlyCheck.checked,
          customIconCombo.currentValue
        )
      } else {
        configManager.addCustomAction(
          customNameField.text,
          customLabelField.text,
          customKindCombo.currentValue,
          customPayloadField.text,
          customRegexField.text,
          customOutputCombo.currentValue,
          customIconOnlyCheck.checked,
          customIconCombo.currentValue
        )
      }
      editingActionId = ""
      customNameField.text = ""
      customLabelField.text = ""
      customPayloadField.text = ""
      customRegexField.text = ""
      customIconOnlyCheck.checked = false
      testSampleField.text = ""
      testResultBanner.visible = false
    }

    Kirigami.FormLayout {
      Flow {
        Kirigami.FormData.label: "Presets:"
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing
        visible: addActionDialog.editingActionId.length === 0

        QQC2.Button {
          text: "Wrap Quotes"
          onClicked: settingsWin.applyActionPreset(
            "Wrap in Double Quotes", "\"\"", "shell", "type",
            "printf '\"%s\"' \"$KPOP_TEXT\"", "", "replace"
          )
        }
        QQC2.Button {
          text: "Backticks"
          onClicked: settingsWin.applyActionPreset(
            "Wrap in Backticks", "`x`", "shell", "code",
            "printf '`%s`' \"$KPOP_TEXT\"", "", "replace"
          )
        }
        QQC2.Button {
          text: "Translate URL"
          onClicked: settingsWin.applyActionPreset(
            "Translate Selection", "Translate", "url", "globe",
            "https://translate.google.com/?sl=auto&tl=en&text={{QUERY}}", "", "open"
          )
        }
        QQC2.Button {
          text: "Open in Terminal"
          onClicked: settingsWin.applyActionPreset(
            "Run in Konsole", "Terminal", "shell", "command",
            "konsole --hold -e bash -c \"$KPOP_TEXT\"", "", "open"
          )
        }
      }

      QQC2.TextField {
        id: customNameField
        Kirigami.FormData.label: "Name:"
        Layout.fillWidth: true
        placeholderText: "e.g. Translate Selection"
      }

      QQC2.TextField {
        id: customLabelField
        Kirigami.FormData.label: "Short Label:"
        Layout.fillWidth: true
        placeholderText: "e.g. Translate"
      }

      QQC2.ComboBox {
        id: customKindCombo
        Kirigami.FormData.label: "Kind:"
        Layout.fillWidth: true
        textRole: "label"
        valueRole: "value"
        model: [
          { label: "Shell Command ($KPOP_TEXT)", value: "shell" },
          { label: "Open URL ({{QUERY}} / {{TEXT}})", value: "url" },
          { label: "KRunner / D-Bus", value: "krunner" }
        ]
      }

      QQC2.ComboBox {
        id: customIconCombo
        Kirigami.FormData.label: "Icon:"
        Layout.fillWidth: true
        textRole: "label"
        valueRole: "value"
        model: [
          { label: "Command / Run", value: "command" },
          { label: "Web / Globe", value: "globe" },
          { label: "Text / Quotes", value: "type" },
          { label: "Code / Markdown", value: "code" },
          { label: "JSON / Braces", value: "braces" },
          { label: "Filter / Sort", value: "filter" },
          { label: "Link", value: "link" },
          { label: "Search", value: "search" },
          { label: "Clock / Time", value: "clock" },
          { label: "Count / Hash", value: "hash" },
          { label: "Folder", value: "folder" },
          { label: "Mail", value: "mail" },
          { label: "Color / Palette", value: "palette" }
        ]
      }

      QQC2.TextField {
        id: customPayloadField
        Kirigami.FormData.label: "Payload:"
        Layout.fillWidth: true
        placeholderText: "Command or URL template"
      }

      QQC2.TextField {
        id: customRegexField
        Kirigami.FormData.label: "Match Regex:"
        Layout.fillWidth: true
        placeholderText: "Optional — empty shows for all text"
      }

      QQC2.ComboBox {
        id: customOutputCombo
        Kirigami.FormData.label: "Output Behavior:"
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

      QQC2.CheckBox {
        id: customIconOnlyCheck
        Kirigami.FormData.label: "Display:"
        text: "Show as icon only in popup bar"
      }

      Kirigami.Separator {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: "Test Action"
      }

      RowLayout {
        Kirigami.FormData.label: "Sample text:"
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        QQC2.TextField {
          id: testSampleField
          Layout.fillWidth: true
          placeholderText: "Enter sample text to test regex & output"
        }

        QQC2.Button {
          text: "Test"
          icon.name: "media-playback-start"
          onClicked: {
            const res = actionRunner.testCustomAction(
              customRegexField.text,
              customKindCombo.currentValue,
              customPayloadField.text,
              testSampleField.text
            )
            testResultBanner.visible = true
            if (!res.regexValid) {
              testResultBanner.type = Kirigami.MessageType.Error
              testResultBanner.text = "Invalid match regex."
            } else if (!res.ok) {
              testResultBanner.type = Kirigami.MessageType.Error
              testResultBanner.text = "Failed: " + (res.stderr || ("exit " + res.exitCode))
            } else {
              const matchNote = res.regexMatched ? "Regex matched" : "Regex did NOT match"
              testResultBanner.type = res.regexMatched ? Kirigami.MessageType.Positive : Kirigami.MessageType.Warning
              testResultBanner.text = matchNote + " → " + (res.stdout || "(empty output)")
            }
          }
        }
      }

      Kirigami.InlineMessage {
        id: testResultBanner
        Layout.fillWidth: true
        visible: false
      }
    }
  }

  globalDrawer: Kirigami.GlobalDrawer {
    id: navDrawer
    title: "KPop"
    titleIcon: "qrc:/qt/qml/org/kde/kpop/qml/icons/org.kde.kpop.svg"
    modal: false
    drawerOpen: true
    collapsible: false
    isMenu: false
    resetMenuOnTriggered: false
    width: Kirigami.Units.gridUnit * 11

    actions: [
      Kirigami.Action {
        text: "General"
        icon.name: "configure"
        checkable: true
        checked: settingsWin.currentSection === 0
        onTriggered: settingsWin.currentSection = 0
      },
      Kirigami.Action {
        text: "Actions"
        icon.name: "view-list-icons"
        checkable: true
        checked: settingsWin.currentSection === 1
        onTriggered: settingsWin.currentSection = 1
      },
      Kirigami.Action {
        text: "Appearance"
        icon.name: "preferences-desktop-color"
        checkable: true
        checked: settingsWin.currentSection === 2
        onTriggered: settingsWin.currentSection = 2
      },
      Kirigami.Action {
        text: "Rules"
        icon.name: "view-filter"
        checkable: true
        checked: settingsWin.currentSection === 3
        onTriggered: settingsWin.currentSection = 3
      }
    ]

    footer: QQC2.Control {
      padding: Kirigami.Units.largeSpacing
      contentItem: RowLayout {
        spacing: Kirigami.Units.smallSpacing

        Rectangle {
          width: Kirigami.Units.smallSpacing * 2
          height: width
          radius: width / 2
          color: configManager.autoPopupEnabled
            ? Kirigami.Theme.positiveTextColor
            : Kirigami.Theme.disabledTextColor
        }

        QQC2.Label {
          Layout.fillWidth: true
          text: configManager.autoPopupEnabled ? "Status: Active" : "Status: Paused"
          color: Kirigami.Theme.disabledTextColor
          font: Kirigami.Theme.smallFont
          elide: Text.ElideRight
        }
      }
    }
  }

  pageStack.initialPage: generalPageComponent

  // Section 0: General
  Component {
    id: generalPageComponent

    Kirigami.ScrollablePage {
      id: generalPage
      title: "General"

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

      Kirigami.FormLayout {
        Kirigami.Separator {
          Kirigami.FormData.isSection: true
          Kirigami.FormData.label: "Startup & Trigger Mode"
        }

        QQC2.Switch {
          id: autoPopupSwitch
          Kirigami.FormData.label: "Automatic triggers:"
          text: "Enable KPop automatic triggers"
          checked: configManager.autoPopupEnabled
          onToggled: generalPage.saveGeneral()
        }

        QQC2.ComboBox {
          id: triggerModeCombo
          enabled: autoPopupSwitch.checked
          Kirigami.FormData.label: "Trigger mode:"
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
          currentIndex: settingsWin.indexForValue(model, configManager.triggerMode)
          onActivated: generalPage.saveGeneral()
        }

        QQC2.Switch {
          id: shakeToggle
          enabled: autoPopupSwitch.checked
          visible: configManager.triggerMode !== "shake"
          Kirigami.FormData.label: "Mouse shake:"
          text: "Also trigger by shaking the mouse"
          checked: configManager.shakeToTrigger
          onToggled: configManager.saveShakeSettings(checked, shakeSensCombo.currentValue)
        }

        QQC2.ComboBox {
          id: shakeSensCombo
          enabled: autoPopupSwitch.checked
          visible: configManager.triggerMode === "shake" || shakeToggle.checked
          Kirigami.FormData.label: "Shake sensitivity:"
          Layout.fillWidth: true
          textRole: "label"
          valueRole: "value"
          model: [
            { label: "Low (wider, vigorous shake)", value: "low" },
            { label: "Medium (balanced)", value: "medium" },
            { label: "High (quick, light shake)", value: "high" }
          ]
          currentIndex: settingsWin.indexForValue(model, configManager.shakeSensitivity)
          onActivated: configManager.saveShakeSettings(shakeToggle.checked, currentValue)
        }

        QQC2.Switch {
          id: autostartSwitch
          Kirigami.FormData.label: "Autostart:"
          text: "Start KPop automatically on Plasma login"
          checked: configManager.autostartEnabled
          onToggled: configManager.setAutostartEnabled(checked)
        }

        QQC2.Switch {
          id: klipperSwitch
          Kirigami.FormData.label: "Clipboard fallback:"
          text: "Use Klipper D-Bus fallback when unfocused reads are stale"
          checked: configManager.klipperFallback
          onToggled: generalPage.saveGeneral()
        }

        Kirigami.Separator {
          Kirigami.FormData.isSection: true
          Kirigami.FormData.label: "Global Shortcut Trigger"
        }

        QQC2.Switch {
          id: shortcutSwitch
          Kirigami.FormData.label: "Global shortcut:"
          text: "Enable global shortcut to summon KPop bar"
          checked: configManager.shortcutEnabled
          onToggled: configManager.saveShortcutSettings(checked, configManager.shortcutFallback)
        }

        RowLayout {
          Kirigami.FormData.label: "Shortcut:"
          spacing: Kirigami.Units.smallSpacing
          enabled: shortcutSwitch.checked

          QQC2.Button {
            id: shortcutRecordBtn
            Layout.preferredWidth: Kirigami.Units.gridUnit * 12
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

          QQC2.Button {
            text: "Reset"
            icon.name: "edit-undo"
            onClicked: {
              settingsWin.recordingShortcut = false
              configManager.saveShortcutSettings(shortcutSwitch.checked, "Meta+Shift+Space")
            }
          }
        }

        Kirigami.Separator {
          Kirigami.FormData.isSection: true
          Kirigami.FormData.label: "Auto-Dismiss Timer"
        }

        RowLayout {
          Kirigami.FormData.label: "Dismiss after:"
          Layout.fillWidth: true
          spacing: Kirigami.Units.smallSpacing

          QQC2.Slider {
            id: dismissSlider
            Layout.fillWidth: true
            from: 0
            to: 60
            stepSize: 1
            value: Math.round(configManager.dismissTimeoutMs / 1000)
            onMoved: {
              dismissSecSpin.value = Math.round(value)
              generalPage.saveGeneral()
            }
          }

          QQC2.SpinBox {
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
              generalPage.saveGeneral()
            }
          }
        }

        QQC2.Label {
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          text: "Timer pauses automatically while your cursor hovers over the popup bar."
          color: Kirigami.Theme.disabledTextColor
          font: Kirigami.Theme.smallFont
        }

        Kirigami.Separator {
          Kirigami.FormData.isSection: true
          Kirigami.FormData.label: "Selection Bounds & Search Engine"
        }

        QQC2.SpinBox {
          id: debounceSpin
          Kirigami.FormData.label: "Debounce delay (ms):"
          from: 0
          to: 2000
          stepSize: 20
          value: configManager.debounceMs
          onValueModified: generalPage.saveGeneral()
        }

        QQC2.SpinBox {
          id: minCharsSpin
          Kirigami.FormData.label: "Minimum characters:"
          from: 1
          to: 100
          value: configManager.minChars
          onValueModified: generalPage.saveGeneral()
        }

        QQC2.SpinBox {
          id: maxCharsSpin
          Kirigami.FormData.label: "Maximum characters:"
          from: 50
          to: 50000
          stepSize: 100
          value: configManager.maxChars
          onValueModified: generalPage.saveGeneral()
        }

        QQC2.TextField {
          id: searchUrlField
          Kirigami.FormData.label: "Search Engine URL:"
          Layout.fillWidth: true
          text: configManager.searchEngineUrl
          placeholderText: "https://duckduckgo.com/?q={{QUERY}}"
          onEditingFinished: generalPage.saveGeneral()
        }

        Flow {
          Kirigami.FormData.label: "Presets:"
          Layout.fillWidth: true
          spacing: Kirigami.Units.smallSpacing

          QQC2.Button {
            text: "DuckDuckGo"
            onClicked: {
              searchUrlField.text = "https://duckduckgo.com/?q={{QUERY}}"
              generalPage.saveGeneral()
            }
          }
          QQC2.Button {
            text: "Kagi"
            onClicked: {
              searchUrlField.text = "https://kagi.com/search?q={{QUERY}}"
              generalPage.saveGeneral()
            }
          }
          QQC2.Button {
            text: "Google"
            onClicked: {
              searchUrlField.text = "https://www.google.com/search?q={{QUERY}}"
              generalPage.saveGeneral()
            }
          }
          QQC2.Button {
            text: "KDE API Docs"
            onClicked: {
              searchUrlField.text = "https://api.kde.org/search.html?query={{QUERY}}"
              generalPage.saveGeneral()
            }
          }
        }

        Kirigami.Separator {
          Kirigami.FormData.isSection: true
          Kirigami.FormData.label: "Wayland & Input"
        }

        QQC2.ComboBox {
          id: genLayerCombo
          Kirigami.FormData.label: "LayerShell level:"
          Layout.fillWidth: true
          textRole: "label"
          valueRole: "value"
          model: [
            { label: "Overlay (above fullscreen & panels)", value: "overlay" },
            { label: "Top (above normal windows)", value: "top" }
          ]
          currentIndex: settingsWin.indexForValue(model, configManager.layerLevel)
          onActivated: configManager.saveWaylandSettings(currentValue, configManager.cursorOffsetY, configManager.popupTheme, configManager.pasteBackend)
        }

        QQC2.ComboBox {
          id: genBackendCombo
          Kirigami.FormData.label: "Paste-back backend:"
          Layout.fillWidth: true
          textRole: "label"
          valueRole: "value"
          model: [
            { label: "libei + RemoteDesktop Portal (native Wayland)", value: "libei" },
            { label: "ydotool (uinput key injection)", value: "ydotool" },
            { label: "Clipboard only (manual Ctrl+V)", value: "wlcopy" }
          ]
          currentIndex: settingsWin.indexForValue(model, configManager.pasteBackend)
          onActivated: configManager.saveWaylandSettings(configManager.layerLevel, configManager.cursorOffsetY, configManager.popupTheme, currentValue)
        }

        QQC2.Label {
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          text: "Status: " + configManager.pasteBackendStatus(genBackendCombo.currentValue)
          color: Kirigami.Theme.disabledTextColor
          font: Kirigami.Theme.smallFont
        }

        Kirigami.Separator {
          Kirigami.FormData.isSection: true
          Kirigami.FormData.label: "Updates"
        }

        QQC2.Label {
          Kirigami.FormData.label: "Installed version:"
          text: "v" + updateChecker.currentVersion
        }

        RowLayout {
          Kirigami.FormData.label: "GitHub releases:"
          spacing: Kirigami.Units.smallSpacing

          QQC2.Button {
            text: updateChecker.checking ? "Checking…" : "Check for Updates"
            icon.name: "view-refresh"
            enabled: !updateChecker.checking
            onClicked: updateChecker.checkForUpdates()
          }

          QQC2.Button {
            visible: updateChecker.status === "update-available"
            highlighted: true
            text: "Open Release Page"
            icon.name: "internet-web-browser"
            onClicked: updateChecker.openReleasePage()
          }

          QQC2.BusyIndicator {
            running: updateChecker.checking
            visible: updateChecker.checking
            implicitWidth: Kirigami.Units.iconSizes.smallMedium
            implicitHeight: Kirigami.Units.iconSizes.smallMedium
          }
        }

        Kirigami.InlineMessage {
          Layout.fillWidth: true
          visible: updateChecker.status !== "idle" && updateChecker.message.length > 0
          type: updateChecker.status === "update-available"
            ? Kirigami.MessageType.Positive
            : updateChecker.status === "error"
            ? Kirigami.MessageType.Error
            : Kirigami.MessageType.Information
          text: updateChecker.message
        }
      }
    }
  }

  // Section 1: Actions
  Component {
    id: actionsPageComponent

    Kirigami.ScrollablePage {
      id: actionsPage
      title: "Actions"

      actions: [
        Kirigami.Action {
          text: "Open Folder"
          icon.name: "folder-open"
          tooltip: configManager.customActionsDir
          onTriggered: configManager.openCustomActionsFolder()
        },
        Kirigami.Action {
          text: "Add Custom Action"
          icon.name: "list-add"
          onTriggered: settingsWin.openAddActionDialog()
        }
      ]

      ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        QQC2.Label {
          Layout.fillWidth: true
          text: "Enable, reorder, or create custom actions stored as individual JSON files in your KPop actions folder."
          color: Kirigami.Theme.disabledTextColor
          font: Kirigami.Theme.smallFont
          wrapMode: Text.WordWrap
        }

        Repeater {
          model: [
            { key: "core", title: "Core Actions" },
            { key: "detector", title: "Smart Detectors" },
            { key: "transform", title: "Text Transforms" },
            { key: "custom", title: "Custom & KDE Actions" }
          ]

          delegate: Kirigami.AbstractCard {
            id: catCard
            required property var modelData
            Layout.fillWidth: true

            contentItem: ColumnLayout {
              spacing: Kirigami.Units.smallSpacing

              Kirigami.Heading {
                level: 4
                text: catCard.modelData.title
              }

              Kirigami.Separator {
                Layout.fillWidth: true
              }

              Repeater {
                id: catRepeater
                model: settingsWin.actionsForCategory(catCard.modelData.key)

                delegate: RowLayout {
                  required property var modelData
                  required property int index
                  Layout.fillWidth: true
                  spacing: Kirigami.Units.smallSpacing

                  Kirigami.Icon {
                    visible: !settingsWin.isBundledIcon(modelData.iconName || "")
                    source: settingsWin.isBundledIcon(modelData.iconName || "") ? "" : (modelData.iconName || "application-x-executable")
                    implicitWidth: Kirigami.Units.iconSizes.small
                    implicitHeight: Kirigami.Units.iconSizes.small
                  }

                  Image {
                    visible: settingsWin.isBundledIcon(modelData.iconName || "")
                    source: settingsWin.isBundledIcon(modelData.iconName || "")
                      ? settingsWin.bundledIconUrl(modelData.iconName, Kirigami.Theme.textColor)
                      : ""
                    Layout.preferredWidth: Kirigami.Units.iconSizes.small
                    Layout.preferredHeight: Kirigami.Units.iconSizes.small
                    sourceSize.width: 32
                    sourceSize.height: 32
                    smooth: true
                  }

                  QQC2.Label {
                    Layout.fillWidth: true
                    text: modelData.name + "  (" + modelData.shortLabel + ")"
                    elide: Text.ElideRight
                  }

                  QQC2.ToolButton {
                    icon.name: "go-up"
                    enabled: index > 0
                    QQC2.ToolTip.visible: hovered
                    QQC2.ToolTip.text: "Move Up"
                    onClicked: configManager.moveAction(modelData.id, -1)
                  }

                  QQC2.ToolButton {
                    icon.name: "go-down"
                    enabled: index < catRepeater.count - 1
                    QQC2.ToolTip.visible: hovered
                    QQC2.ToolTip.text: "Move Down"
                    onClicked: configManager.moveAction(modelData.id, 1)
                  }

                  QQC2.CheckBox {
                    text: "Icon only"
                    checked: Boolean(modelData.iconOnly)
                    onToggled: configManager.setActionIconOnly(modelData.id, checked)
                  }

                  QQC2.Switch {
                    checked: Boolean(modelData.enabled)
                    onToggled: configManager.setActionEnabled(modelData.id, checked)
                  }

                  QQC2.ToolButton {
                    visible: catCard.modelData.key === "custom"
                    icon.name: "document-edit"
                    QQC2.ToolTip.visible: hovered
                    QQC2.ToolTip.text: "Edit Custom Action"
                    onClicked: settingsWin.openEditActionDialog(modelData)
                  }

                  QQC2.ToolButton {
                    visible: catCard.modelData.key === "custom"
                    icon.name: "edit-delete"
                    QQC2.ToolTip.visible: hovered
                    QQC2.ToolTip.text: "Delete Custom Action"
                    onClicked: {
                      deleteActionDialog.targetActionId = modelData.id
                      deleteActionDialog.targetActionName = modelData.name
                      deleteActionDialog.open()
                    }
                  }
                }
              }
            }
          }
        }
      }
    }
  }

  // Section 2: Appearance
  Component {
    id: appearancePageComponent

    Kirigami.ScrollablePage {
      id: appearancePage
      title: "Appearance"

      actions: [
        Kirigami.Action {
          text: "Reset Colors"
          icon.name: "edit-undo"
          visible: configManager.popupTheme === "custom"
          onTriggered: configManager.resetCustomColors()
        }
      ]

      function saveWayland() {
        configManager.saveWaylandSettings(
          configManager.layerLevel,
          offsetSpin.value,
          themeCombo.currentValue,
          configManager.pasteBackend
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

      ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Kirigami.FormLayout {
          Layout.fillWidth: true

          Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: "Popup Bar"
          }

          QQC2.ComboBox {
            id: themeCombo
            Kirigami.FormData.label: "Popup theme:"
            Layout.fillWidth: true
            textRole: "label"
            valueRole: "value"
            model: [
              { label: "Follow Plasma System Palette", value: "system" },
              { label: "Breeze Dark", value: "breeze-dark" },
              { label: "Breeze Light", value: "breeze-light" },
              { label: "Custom Colors", value: "custom" }
            ]
            currentIndex: settingsWin.indexForValue(model, configManager.popupTheme)
            onActivated: appearancePage.saveWayland()
          }

          QQC2.SpinBox {
            id: offsetSpin
            Kirigami.FormData.label: "Cursor vertical offset (px):"
            from: 0
            to: 120
            value: configManager.cursorOffsetY
            onValueModified: appearancePage.saveWayland()
          }

          Kirigami.Separator {
            visible: configManager.popupTheme === "custom"
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: "Custom Popup Colors"
          }

          RowLayout {
            visible: configManager.popupTheme === "custom"
            Kirigami.FormData.label: "Background:"
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            QQC2.Button {
              implicitWidth: Kirigami.Units.gridUnit * 2
              implicitHeight: Kirigami.Units.gridUnit * 1.4
              background: Rectangle {
                radius: Kirigami.Units.cornerRadius
                color: configManager.customBgColor
                border.width: 1
                border.color: Kirigami.Theme.disabledTextColor
              }
              onClicked: {
                settingsWin.activeColorTarget = "bg"
                colorPicker.selectedColor = configManager.customBgColor
                colorPicker.open()
              }
            }
            QQC2.TextField {
              id: bgHexField
              Layout.fillWidth: true
              text: configManager.customBgColor
              placeholderText: "#1B1E20"
              onEditingFinished: appearancePage.saveColors()
            }
          }

          RowLayout {
            visible: configManager.popupTheme === "custom"
            Kirigami.FormData.label: "Border:"
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            QQC2.Button {
              implicitWidth: Kirigami.Units.gridUnit * 2
              implicitHeight: Kirigami.Units.gridUnit * 1.4
              background: Rectangle {
                radius: Kirigami.Units.cornerRadius
                color: configManager.customBorderColor
                border.width: 1
                border.color: Kirigami.Theme.disabledTextColor
              }
              onClicked: {
                settingsWin.activeColorTarget = "border"
                colorPicker.selectedColor = configManager.customBorderColor
                colorPicker.open()
              }
            }
            QQC2.TextField {
              id: borderHexField
              Layout.fillWidth: true
              text: configManager.customBorderColor
              placeholderText: "#31363B"
              onEditingFinished: appearancePage.saveColors()
            }
          }

          RowLayout {
            visible: configManager.popupTheme === "custom"
            Kirigami.FormData.label: "Text & Icons:"
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            QQC2.Button {
              implicitWidth: Kirigami.Units.gridUnit * 2
              implicitHeight: Kirigami.Units.gridUnit * 1.4
              background: Rectangle {
                radius: Kirigami.Units.cornerRadius
                color: configManager.customTextColor
                border.width: 1
                border.color: Kirigami.Theme.disabledTextColor
              }
              onClicked: {
                settingsWin.activeColorTarget = "text"
                colorPicker.selectedColor = configManager.customTextColor
                colorPicker.open()
              }
            }
            QQC2.TextField {
              id: textHexField
              Layout.fillWidth: true
              text: configManager.customTextColor
              placeholderText: "#EFF0F1"
              onEditingFinished: appearancePage.saveColors()
            }
          }

          RowLayout {
            visible: configManager.popupTheme === "custom"
            Kirigami.FormData.label: "Hover Accent:"
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            QQC2.Button {
              implicitWidth: Kirigami.Units.gridUnit * 2
              implicitHeight: Kirigami.Units.gridUnit * 1.4
              background: Rectangle {
                radius: Kirigami.Units.cornerRadius
                color: configManager.customHoverColor
                border.width: 1
                border.color: Kirigami.Theme.disabledTextColor
              }
              onClicked: {
                settingsWin.activeColorTarget = "hover"
                colorPicker.selectedColor = configManager.customHoverColor
                colorPicker.open()
              }
            }
            QQC2.TextField {
              id: hoverHexField
              Layout.fillWidth: true
              text: configManager.customHoverColor
              placeholderText: "#1D99F3"
              onEditingFinished: appearancePage.saveColors()
            }
          }
        }

        Kirigami.AbstractCard {
          id: previewCard
          Layout.fillWidth: true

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
            : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.2)
          property color previewText: configManager.popupTheme === "custom"
            ? configManager.customTextColor
            : configManager.popupTheme === "breeze-light"
            ? "#232629"
            : configManager.popupTheme === "breeze-dark"
            ? "#EFF0F1"
            : Kirigami.Theme.textColor
          property color previewHover: configManager.popupTheme === "custom"
            ? configManager.customHoverColor
            : Kirigami.Theme.highlightColor

          contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Heading {
              level: 4
              text: "Live Preview"
            }

            Kirigami.Separator {
              Layout.fillWidth: true
            }

            Item {
              Layout.fillWidth: true
              implicitHeight: Kirigami.Units.gridUnit * 3.5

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
                    model: settingsWin.enabledPreviewActions()

                    delegate: QQC2.Button {
                      id: prevBtn
                      required property var modelData
                      flat: true
                      padding: 6
                      leftPadding: modelData.iconOnly ? 8 : 10
                      rightPadding: modelData.iconOnly ? 8 : 10

                      contentItem: Item {
                        implicitWidth: prevBtn.modelData.iconOnly ? Kirigami.Units.iconSizes.small : prevTxt.implicitWidth
                        implicitHeight: Math.max(Kirigami.Units.iconSizes.small, prevTxt.implicitHeight)

                        Kirigami.Icon {
                          anchors.centerIn: parent
                          visible: prevBtn.modelData.iconOnly && !settingsWin.isBundledIcon(prevBtn.modelData.icon)
                          source: settingsWin.isBundledIcon(prevBtn.modelData.icon) ? "" : prevBtn.modelData.icon
                          isMask: true
                          color: prevBtn.hovered ? "#FFFFFF" : previewCard.previewText
                          implicitWidth: Kirigami.Units.iconSizes.small
                          implicitHeight: Kirigami.Units.iconSizes.small
                        }

                        Image {
                          anchors.centerIn: parent
                          visible: prevBtn.modelData.iconOnly && settingsWin.isBundledIcon(prevBtn.modelData.icon)
                          source: settingsWin.isBundledIcon(prevBtn.modelData.icon)
                            ? settingsWin.bundledIconUrl(prevBtn.modelData.icon, prevBtn.hovered ? Qt.color("#FFFFFF") : previewCard.previewText)
                            : ""
                          width: Kirigami.Units.iconSizes.small
                          height: Kirigami.Units.iconSizes.small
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

                  QQC2.Button {
                    id: prevDotsBtn
                    flat: true
                    padding: 6
                    leftPadding: 6
                    rightPadding: 6

                    contentItem: Item {
                      implicitWidth: Kirigami.Units.iconSizes.small
                      implicitHeight: Kirigami.Units.iconSizes.small

                      Image {
                        anchors.centerIn: parent
                        source: settingsWin.bundledIconUrl("dots-vertical", prevDotsBtn.hovered ? Qt.color("#FFFFFF") : previewCard.previewText)
                        width: Kirigami.Units.iconSizes.small
                        height: Kirigami.Units.iconSizes.small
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
        }
      }
    }
  }

  // Section 3: Rules
  Component {
    id: rulesPageComponent

    Kirigami.ScrollablePage {
      id: rulesPage
      title: "Rules"

      ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Kirigami.AbstractCard {
          Layout.fillWidth: true

          contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Heading {
              level: 4
              text: "App Selector"
            }

            Kirigami.SearchField {
              id: appSearchField
              Layout.fillWidth: true
              placeholderText: "Search installed apps or recently focused KWin windows…"
            }

            ListView {
              Layout.fillWidth: true
              implicitHeight: Kirigami.Units.gridUnit * 9
              clip: true
              model: settingsWin.filteredApps(appSearchField.text)
              spacing: Kirigami.Units.smallSpacing

              delegate: RowLayout {
                required property var modelData
                width: ListView.view.width
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Icon {
                  source: modelData.icon
                  implicitWidth: Kirigami.Units.iconSizes.smallMedium
                  implicitHeight: Kirigami.Units.iconSizes.smallMedium
                }

                QQC2.Label {
                  Layout.fillWidth: true
                  text: modelData.name + "  [" + modelData.resourceClass + "]"
                  elide: Text.ElideRight
                }

                QQC2.Label {
                  text: modelData.source
                  font: Kirigami.Theme.smallFont
                  color: Kirigami.Theme.disabledTextColor
                }

                QQC2.Button {
                  text: "Allow"
                  icon.name: "list-add"
                  onClicked: configManager.addAllowedWindowClass(modelData.resourceClass)
                }

                QQC2.Button {
                  text: "Exclude"
                  icon.name: "list-remove"
                  onClicked: configManager.addExcludedWindowClass(modelData.resourceClass)
                }
              }
            }

            RowLayout {
              Layout.fillWidth: true
              spacing: Kirigami.Units.smallSpacing

              QQC2.TextField {
                id: manualClassField
                Layout.fillWidth: true
                placeholderText: "Or type a KWin resourceClass manually (e.g. org.kde.kate)"
              }

              QQC2.Button {
                text: "Allow"
                icon.name: "list-add"
                onClicked: {
                  if (configManager.addAllowedWindowClass(manualClassField.text)) {
                    manualClassField.text = ""
                  }
                }
              }

              QQC2.Button {
                text: "Exclude"
                icon.name: "list-remove"
                onClicked: {
                  if (configManager.addExcludedWindowClass(manualClassField.text)) {
                    manualClassField.text = ""
                  }
                }
              }
            }
          }
        }

        Kirigami.AbstractCard {
          Layout.fillWidth: true

          contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Heading {
              level: 4
              text: "Allow List (Only Run in These Apps)"
            }

            Kirigami.InlineMessage {
              Layout.fillWidth: true
              visible: true
              type: configManager.allowedWindowClasses.length === 0
                ? Kirigami.MessageType.Information
                : Kirigami.MessageType.Positive
              text: configManager.allowedWindowClasses.length === 0
                ? "Empty — KPop currently runs in all apps except those in the Exclusion List."
                : "Active — KPop will ONLY auto-popup in the apps listed below (minus exclusions)."
            }

            Repeater {
              model: configManager.allowedWindowClasses

              delegate: RowLayout {
                required property string modelData
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                QQC2.Label {
                  Layout.fillWidth: true
                  text: modelData
                }

                QQC2.Button {
                  text: "Remove"
                  icon.name: "list-remove"
                  onClicked: configManager.removeAllowedWindowClass(modelData)
                }
              }
            }
          }
        }

        Kirigami.AbstractCard {
          Layout.fillWidth: true

          contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Heading {
              level: 4
              text: "Exclusion List (Never Run in These Apps)"
            }

            Kirigami.InlineMessage {
              Layout.fillWidth: true
              visible: true
              type: Kirigami.MessageType.Information
              text: "Auto-popup is always suppressed in these apps (global shortcut still works)."
            }

            Repeater {
              model: configManager.excludedWindowClasses

              delegate: RowLayout {
                required property string modelData
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                QQC2.Label {
                  Layout.fillWidth: true
                  text: modelData
                }

                QQC2.Button {
                  text: "Remove"
                  icon.name: "list-remove"
                  onClicked: configManager.removeExcludedWindowClass(modelData)
                }
              }
            }
          }
        }
      }
    }
  }
}

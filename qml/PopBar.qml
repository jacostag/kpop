import QtQuick
import QtQuick.Layouts

Window {
  id: root
  visible: false
  color: "transparent"
  flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus | Qt.ToolTip

  property string themeMode: configManager.popupTheme
  property color baseBgColor: themeMode === "custom"
    ? configManager.customBgColor
    : themeMode === "breeze-light"
    ? "#FCFCFC"
    : themeMode === "breeze-dark"
    ? "#1B1E20"
    : palette.window
  property color bgColor: Qt.rgba(baseBgColor.r, baseBgColor.g, baseBgColor.b, 0.88)
  property color borderColor: themeMode === "custom"
    ? configManager.customBorderColor
    : themeMode === "breeze-light"
    ? "#D5DAE0"
    : themeMode === "breeze-dark"
    ? "#31363B"
    : palette.mid
  property color textColor: themeMode === "custom"
    ? configManager.customTextColor
    : themeMode === "breeze-light"
    ? "#232629"
    : themeMode === "breeze-dark"
    ? "#EFF0F1"
    : palette.windowText
  property color hoverColor: themeMode === "custom"
    ? configManager.customHoverColor
    : palette.highlight

  property string hoveredLabel: ""
  property real hoveredCenterX: width / 2
  property string inlineCountText: ""
  property bool menuOpen: false
  readonly property int maxVisibleActions: 7
  readonly property int tooltipAreaHeight: 28

  function tintHex(c) {
    const r = Math.round(c.r * 255).toString(16).padStart(2, "0")
    const g = Math.round(c.g * 255).toString(16).padStart(2, "0")
    const b = Math.round(c.b * 255).toString(16).padStart(2, "0")
    return r + g + b
  }

  function iconUrl(name, c) {
    if (typeof name !== "string" || name.length === 0) {
      return ""
    }
    const hex = tintHex(c)
    if (name.indexOf("kpop:") === 0) {
      return "image://kpop-icon/" + name.slice(5) + "/" + hex
    }
    return "image://kpop-icon/theme/" + name + "/" + hex
  }

  property var activeActions: selectionMonitor.visible
    ? actionRunner.matchingActions(selectionMonitor.currentText)
    : []
  property var visibleActions: activeActions.slice(0, maxVisibleActions)
  property var overflowActions: activeActions.slice(maxVisibleActions)

  width: Math.max(barContainer.implicitWidth + 12, hoverPill.implicitWidth + 16, menuOpen ? overflowMenu.implicitWidth + 16 : 0)
  height: barContainer.implicitHeight + Math.max(tooltipAreaHeight, menuOpen ? overflowMenu.implicitHeight + 10 : 0) + 12

  Connections {
    target: selectionMonitor
    function onVisibleChanged() {
      if (!selectionMonitor.visible) {
        root.hoveredLabel = ""
        root.inlineCountText = ""
        root.menuOpen = false
      }
    }
    function onCurrentTextChanged() {
      root.inlineCountText = ""
      root.menuOpen = false
    }
  }

  SystemPalette {
    id: palette
    colorGroup: SystemPalette.Active
  }

  // Compact overflow + quick-actions menu above the ⋮ button
  Rectangle {
    id: overflowMenu
    visible: root.menuOpen && root.visible
    anchors.right: barContainer.right
    anchors.bottom: barContainer.top
    anchors.bottomMargin: 6
    radius: 10
    color: root.bgColor
    border.width: 1
    border.color: root.borderColor
    implicitWidth: Math.max(170, menuCol.implicitWidth + 12)
    implicitHeight: menuCol.implicitHeight + 12

    HoverHandler {
      onHoveredChanged: {
        if (hovered) {
          selectionMonitor.setHovered(true)
        }
      }
    }

    ColumnLayout {
      id: menuCol
      anchors.fill: parent
      anchors.margins: 6
      spacing: 2

      Repeater {
        model: root.overflowActions

        delegate: Rectangle {
          id: ovItem
          required property var modelData
          Layout.fillWidth: true
          implicitWidth: ovText.implicitWidth + 20
          implicitHeight: ovText.implicitHeight + 10
          radius: 6
          color: ovHover.hovered ? root.hoverColor : "transparent"

          HoverHandler {
            id: ovHover
            cursorShape: Qt.PointingHandCursor
          }

          TapHandler {
            onTapped: {
              root.menuOpen = false
              actionRunner.executeAction(ovItem.modelData.id, selectionMonitor.currentText)
              selectionMonitor.dismiss()
            }
          }

          Text {
            id: ovText
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: 10
            text: ovItem.modelData.name
            font.pixelSize: 12
            font.weight: Font.Medium
            color: ovHover.hovered ? "#FFFFFF" : root.textColor
          }
        }
      }

      Rectangle {
        visible: root.overflowActions.length > 0
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        Layout.topMargin: 2
        Layout.bottomMargin: 2
        color: root.borderColor
        opacity: 0.6
      }

      Rectangle {
        id: excludeItem
        visible: selectionMonitor.activeWindowClass.length > 0
        Layout.fillWidth: true
        implicitWidth: excludeText.implicitWidth + 20
        implicitHeight: excludeText.implicitHeight + 10
        radius: 6
        color: excludeHover.hovered ? root.hoverColor : "transparent"

        HoverHandler {
          id: excludeHover
          cursorShape: Qt.PointingHandCursor
        }

        TapHandler {
          onTapped: {
            configManager.addExcludedWindowClass(selectionMonitor.activeWindowClass)
            root.menuOpen = false
            selectionMonitor.dismiss()
          }
        }

        Text {
          id: excludeText
          anchors.verticalCenter: parent.verticalCenter
          anchors.left: parent.left
          anchors.leftMargin: 10
          text: "Exclude \"" + selectionMonitor.activeWindowClass + "\""
          font.pixelSize: 12
          font.weight: Font.Medium
          color: excludeHover.hovered ? "#FFFFFF" : root.textColor
        }
      }

      Rectangle {
        id: settingsMenuItem
        Layout.fillWidth: true
        implicitWidth: settingsMenuText.implicitWidth + 20
        implicitHeight: settingsMenuText.implicitHeight + 10
        radius: 6
        color: settingsMenuHover.hovered ? root.hoverColor : "transparent"

        HoverHandler {
          id: settingsMenuHover
          cursorShape: Qt.PointingHandCursor
        }

        TapHandler {
          onTapped: {
            root.menuOpen = false
            selectionMonitor.dismiss()
            selectionMonitor.openSettings()
          }
        }

        Text {
          id: settingsMenuText
          anchors.verticalCenter: parent.verticalCenter
          anchors.left: parent.left
          anchors.leftMargin: 10
          text: "Settings…"
          font.pixelSize: 12
          font.weight: Font.Medium
          color: settingsMenuHover.hovered ? "#FFFFFF" : root.textColor
        }
      }
    }
  }

  // Floating hover label rendered directly ON TOP of hovered buttons
  Rectangle {
    id: hoverPill
    y: 2
    x: Math.max(6, Math.min(root.width - width - 6, root.hoveredCenterX - width / 2))
    radius: 6
    color: root.bgColor
    border.width: 1
    border.color: root.borderColor
    implicitWidth: hoverText.implicitWidth + 14
    implicitHeight: hoverText.implicitHeight + 6
    opacity: root.hoveredLabel.length > 0 && root.visible && !root.menuOpen ? 1.0 : 0.0
    visible: opacity > 0.01

    Behavior on opacity {
      NumberAnimation { duration: 100; easing.type: Easing.OutCubic }
    }

    Text {
      id: hoverText
      anchors.centerIn: parent
      text: root.hoveredLabel
      font.pixelSize: 11
      font.weight: Font.Medium
      color: root.textColor
    }
  }

  Rectangle {
    id: barContainer
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.bottom: parent.bottom
    anchors.bottomMargin: 6
    radius: 10
    color: root.bgColor
    border.width: 1
    border.color: root.borderColor
    implicitWidth: buttonRow.implicitWidth + 12
    implicitHeight: buttonRow.implicitHeight + 10

    opacity: root.visible ? 1.0 : 0.0
    scale: root.visible ? 1.0 : 0.96

    Behavior on opacity {
      NumberAnimation { duration: 130; easing.type: Easing.OutCubic }
    }
    Behavior on scale {
      NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
    }

    HoverHandler {
      onHoveredChanged: {
        selectionMonitor.setHovered(hovered)
        if (!hovered) {
          root.hoveredLabel = ""
        }
      }
    }

    RowLayout {
      id: buttonRow
      anchors.centerIn: parent
      spacing: 2

      Repeater {
        model: root.visibleActions

        delegate: Rectangle {
          id: actionBtn
          required property var modelData
          property bool isCountAction: modelData.executionKind === "word_count"
          property bool showingInlineCount: isCountAction && root.inlineCountText.length > 0
          property bool isIconOnly: Boolean(modelData.iconOnly) && !showingInlineCount
          property bool hovered: actionHover.hovered

          radius: 7
          color: hovered ? root.hoverColor : "transparent"
          implicitWidth: (isIconOnly ? 16 : labelItem.implicitWidth) + (isIconOnly ? 16 : 20)
          implicitHeight: Math.max(16, labelItem.implicitHeight) + 12

          HoverHandler {
            id: actionHover
            cursorShape: Qt.PointingHandCursor
            onHoveredChanged: {
              const showTip = actionBtn.isIconOnly || actionBtn.modelData.name !== actionBtn.modelData.label
              if (hovered && showTip) {
                const pt = actionBtn.mapToItem(root.contentItem, actionBtn.width / 2, 0)
                root.hoveredCenterX = pt.x
                root.hoveredLabel = actionBtn.modelData.name
              } else if (!hovered && root.hoveredLabel === actionBtn.modelData.name) {
                root.hoveredLabel = ""
              }
            }
          }

          TapHandler {
            onTapped: {
              if (actionBtn.isCountAction) {
                root.inlineCountText = actionRunner.executeAction(
                  actionBtn.modelData.id,
                  selectionMonitor.currentText
                )
                root.hoveredLabel = ""
              } else {
                actionRunner.executeAction(actionBtn.modelData.id, selectionMonitor.currentText)
                selectionMonitor.dismiss()
              }
            }
          }

          Image {
            id: actionIcon
            anchors.centerIn: parent
            visible: actionBtn.isIconOnly
            source: actionBtn.isIconOnly
              ? root.iconUrl(
                  actionBtn.modelData.iconName,
                  actionBtn.hovered ? Qt.color("#FFFFFF") : root.textColor
                )
              : ""
            width: 16
            height: 16
            sourceSize.width: 32
            sourceSize.height: 32
            smooth: true
          }

          Text {
            id: labelItem
            anchors.centerIn: parent
            visible: !actionBtn.isIconOnly
            text: actionBtn.showingInlineCount ? root.inlineCountText : actionBtn.modelData.label
            font.pixelSize: 12
            font.weight: Font.Medium
            color: actionBtn.hovered ? "#FFFFFF" : root.textColor
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
          }
        }
      }

      Rectangle {
        Layout.preferredWidth: 1
        Layout.preferredHeight: 18
        Layout.leftMargin: 2
        Layout.rightMargin: 2
        color: root.borderColor
        opacity: 0.7
      }

      Rectangle {
        id: settingsDotsBtn
        property bool hovered: dotsHover.hovered

        radius: 7
        color: hovered ? root.hoverColor : "transparent"
        implicitWidth: 28
        implicitHeight: 28

        HoverHandler {
          id: dotsHover
          cursorShape: Qt.PointingHandCursor
          onHoveredChanged: {
            if (hovered && !root.menuOpen) {
              const pt = settingsDotsBtn.mapToItem(root.contentItem, settingsDotsBtn.width / 2, 0)
              root.hoveredCenterX = pt.x
              root.hoveredLabel = root.overflowActions.length > 0 ? "More & Settings" : "Menu"
            } else if (!hovered && (root.hoveredLabel === "More & Settings" || root.hoveredLabel === "Menu")) {
              root.hoveredLabel = ""
            }
          }
        }

        TapHandler {
          onTapped: {
            root.hoveredLabel = ""
            root.menuOpen = !root.menuOpen
          }
        }

        Image {
          id: dotsIcon
          anchors.centerIn: parent
          source: root.iconUrl("kpop:dots-vertical", settingsDotsBtn.hovered ? Qt.color("#FFFFFF") : root.textColor)
          width: 16
          height: 16
          sourceSize.width: 32
          sourceSize.height: 32
          smooth: true
        }
      }
    }
  }
}

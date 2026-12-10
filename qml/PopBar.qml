import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Window {
  id: root
  visible: selectionMonitor.visible
  color: "transparent"
  flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus | Qt.ToolTip

  property string themeMode: configManager.popupTheme
  property color bgColor: themeMode === "custom"
    ? configManager.customBgColor
    : themeMode === "breeze-light"
    ? "#FCFCFC"
    : themeMode === "breeze-dark"
    ? "#1B1E20"
    : palette.window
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
    : "#1D99F3"

  property string hoveredLabel: ""
  property real hoveredCenterX: width / 2
  property string inlineCountText: ""
  readonly property int tooltipAreaHeight: 28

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

  property var activeActions: selectionMonitor.visible
    ? actionRunner.matchingActions(selectionMonitor.currentText)
    : []

  width: Math.max(barContainer.implicitWidth + 12, hoverPill.implicitWidth + 16)
  height: barContainer.implicitHeight + tooltipAreaHeight + 12

  Connections {
    target: selectionMonitor
    function onVisibleChanged() {
      if (!selectionMonitor.visible) {
        root.hoveredLabel = ""
        root.inlineCountText = ""
      }
    }
    function onCurrentTextChanged() {
      root.inlineCountText = ""
    }
  }

  SystemPalette {
    id: palette
    colorGroup: SystemPalette.Active
  }

  // Floating hover label rendered directly ON TOP of hovered icon-only buttons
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
    opacity: root.hoveredLabel.length > 0 && root.visible ? 1.0 : 0.0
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
        model: root.activeActions

        delegate: Button {
          id: actionBtn
          required property var modelData
          property bool isCountAction: modelData.executionKind === "word_count"
          property bool showingInlineCount: isCountAction && root.inlineCountText.length > 0
          property bool isIconOnly: Boolean(modelData.iconOnly) && !showingInlineCount

          text: showingInlineCount ? root.inlineCountText : modelData.label
          flat: true
          padding: 6
          leftPadding: isIconOnly ? 8 : 10
          rightPadding: isIconOnly ? 8 : 10

          onHoveredChanged: {
            if (hovered && isIconOnly) {
              const pt = actionBtn.mapToItem(root.contentItem, actionBtn.width / 2, 0)
              root.hoveredCenterX = pt.x
              root.hoveredLabel = modelData.name
            } else if (!hovered && root.hoveredLabel === modelData.name) {
              root.hoveredLabel = ""
            }
          }

          contentItem: Item {
            implicitWidth: actionBtn.isIconOnly ? 16 : labelItem.implicitWidth
            implicitHeight: Math.max(16, labelItem.implicitHeight)

            Kirigami.Icon {
              id: iconItem
              anchors.centerIn: parent
              visible: actionBtn.isIconOnly && !root.isBundledIcon(modelData.iconName)
              source: root.isBundledIcon(modelData.iconName) ? "" : modelData.iconName
              isMask: true
              color: actionBtn.hovered ? "#FFFFFF" : root.textColor
              implicitWidth: 16
              implicitHeight: 16
            }

            Image {
              id: bundledIconItem
              anchors.centerIn: parent
              visible: actionBtn.isIconOnly && root.isBundledIcon(modelData.iconName)
              source: root.isBundledIcon(modelData.iconName)
                ? root.bundledIconUrl(modelData.iconName, actionBtn.hovered ? Qt.color("#FFFFFF") : root.textColor)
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
              text: actionBtn.text
              font.pixelSize: 12
              font.weight: Font.Medium
              color: actionBtn.hovered ? "#FFFFFF" : root.textColor
              verticalAlignment: Text.AlignVCenter
              horizontalAlignment: Text.AlignHCenter
            }
          }

          background: Rectangle {
            radius: 7
            color: actionBtn.hovered ? root.hoverColor : "transparent"
          }

          onClicked: {
            if (actionBtn.isCountAction) {
              root.inlineCountText = actionRunner.executeAction(modelData.id, selectionMonitor.currentText)
              root.hoveredLabel = ""
            } else {
              actionRunner.executeAction(modelData.id, selectionMonitor.currentText)
              selectionMonitor.dismiss()
            }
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

      Button {
        id: settingsDotsBtn
        flat: true
        padding: 6
        leftPadding: 6
        rightPadding: 6

        onHoveredChanged: {
          if (hovered) {
            const pt = settingsDotsBtn.mapToItem(root.contentItem, settingsDotsBtn.width / 2, 0)
            root.hoveredCenterX = pt.x
            root.hoveredLabel = "Settings"
          } else if (root.hoveredLabel === "Settings") {
            root.hoveredLabel = ""
          }
        }

        contentItem: Item {
          implicitWidth: 16
          implicitHeight: 16

          Image {
            id: dotsIcon
            anchors.centerIn: parent
            source: root.bundledIconUrl("dots-vertical", settingsDotsBtn.hovered ? Qt.color("#FFFFFF") : root.textColor)
            width: 16
            height: 16
            sourceSize.width: 32
            sourceSize.height: 32
            smooth: true
          }
        }

        background: Rectangle {
          radius: 7
          color: settingsDotsBtn.hovered ? root.hoverColor : "transparent"
        }

        onClicked: {
          selectionMonitor.dismiss()
          selectionMonitor.openSettings()
        }
      }
    }
  }
}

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

  property var activeActions: selectionMonitor.visible
    ? actionRunner.matchingActions(selectionMonitor.currentText)
    : []

  width: barContainer.implicitWidth + 12
  height: barContainer.implicitHeight + 12

  SystemPalette {
    id: palette
    colorGroup: SystemPalette.Active
  }

  Rectangle {
    id: barContainer
    anchors.centerIn: parent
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
      onHoveredChanged: selectionMonitor.setHovered(hovered)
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
          property bool isIconOnly: Boolean(modelData.iconOnly)

          text: modelData.label
          flat: true
          padding: 6
          leftPadding: isIconOnly ? 8 : 10
          rightPadding: isIconOnly ? 8 : 10

          ToolTip.visible: actionBtn.hovered && isIconOnly
          ToolTip.delay: 300
          ToolTip.text: modelData.name

          contentItem: Item {
            implicitWidth: actionBtn.isIconOnly ? iconItem.implicitWidth : labelItem.implicitWidth
            implicitHeight: Math.max(iconItem.implicitHeight, labelItem.implicitHeight)

            Kirigami.Icon {
              id: iconItem
              anchors.centerIn: parent
              visible: actionBtn.isIconOnly
              source: modelData.iconName
              isMask: true
              color: actionBtn.hovered ? "#FFFFFF" : root.textColor
              implicitWidth: 16
              implicitHeight: 16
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
            actionRunner.executeAction(modelData.id, selectionMonitor.currentText)
            selectionMonitor.dismiss()
          }
        }
      }
    }
  }
}

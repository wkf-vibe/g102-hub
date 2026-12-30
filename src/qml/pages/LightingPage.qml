import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ScrollView {
    id: root
    clip: true
    contentWidth: availableWidth

    property int colorTargetType: 0 // 0=primary, 1=zone, 2=paletteItem, 3=addPalette
    property int colorTargetIndex: 0

    ColorDialog {
        id: colorDialog
        title: "选择 RGB 颜色"
        onAccepted: {
            if (root.colorTargetType === 0) {
                appController.setPrimaryColor(selectedColor);
            } else if (root.colorTargetType === 1) {
                appController.setZoneColor(root.colorTargetIndex, selectedColor);
            } else if (root.colorTargetType === 2) {
                appController.updateSoftwarePaletteColor(root.colorTargetIndex, selectedColor);
            } else if (root.colorTargetType === 3) {
                appController.addSoftwarePaletteColor(selectedColor);
            }
        }
    }

    function openPicker(type, index, initialColor) {
        root.colorTargetType = type;
        root.colorTargetIndex = index;
        colorDialog.selectedColor = initialColor;
        colorDialog.open();
    }

    ColumnLayout {
        width: root.availableWidth
        spacing: 18

        ColumnLayout {
            spacing: 4
            Label {
                text: "LIGHTSYNC 三区 RGB 灯光"
                font.pixelSize: 20
                font.bold: true
            }
            Label {
                text: "支持 G102 LIGHTSYNC 硬件原生灯效与软件实时帧驱动多色流光队列（切回硬件模式自动休眠零占用）。"
                font.pixelSize: 12
                opacity: 0.7
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }

        // Mode selector grid
        GroupBox {
            title: "灯效模式"
            Layout.fillWidth: true

            GridLayout {
                anchors.fill: parent
                columns: 4
                columnSpacing: 8
                rowSpacing: 8

                Repeater {
                    model: [
                        { id: 0, name: "关闭" },
                        { id: 1, name: "单色常亮" },
                        { id: 3, name: "呼吸" },
                        { id: 2, name: "色环循环" },
                        { id: 4, name: "三区渐变" },
                        { id: 5, name: "彩色波浪" },
                        { id: 6, name: "软件实时流光" }
                    ]

                    Button {
                        Layout.fillWidth: true
                        checkable: true
                        checked: appController.rgbMode === modelData.id
                        highlighted: checked
                        text: modelData.name
                        onClicked: appController.setRgbMode(modelData.id)
                    }
                }
            }
        }

        // Primary color (for Solid & Breathing)
        GroupBox {
            title: "主颜色"
            Layout.fillWidth: true
            visible: appController.rgbMode === 1 || appController.rgbMode === 3

            RowLayout {
                anchors.fill: parent
                spacing: 10

                Rectangle {
                    width: 44; height: 32; radius: 6
                    color: appController.primaryColor
                    border.color: "#888"
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.openPicker(0, 0, appController.primaryColor)
                    }
                }
                Button {
                    text: "自定义取色 (" + appController.primaryColor.toString().toUpperCase() + ")"
                    onClicked: root.openPicker(0, 0, appController.primaryColor)
                }

                Repeater {
                    model: ["#00D2FF", "#7B2FF7", "#FF2E93", "#22C55E", "#F59E0B", "#FFFFFF"]
                    Rectangle {
                        width: 24; height: 24; radius: 12
                        color: modelData
                        border.color: "#666"
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: appController.setPrimaryColor(modelData)
                        }
                    }
                }
            }
        }

        // 3-Zone Independent Colors (TripleBlend)
        GroupBox {
            title: "三区独立配色（左 · 中 · 右）"
            Layout.fillWidth: true
            visible: appController.rgbMode === 4

            RowLayout {
                anchors.fill: parent
                spacing: 16

                Repeater {
                    model: [
                        { label: "左区 (Zone 1)", col: appController.zoneColor0 },
                        { label: "中区 / G 标 (Zone 2)", col: appController.zoneColor1 },
                        { label: "右区 (Zone 3)", col: appController.zoneColor2 }
                    ]

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label { text: modelData.label; font.pixelSize: 12 }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 40
                            radius: 8
                            color: modelData.col
                            border.color: "#888"
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.openPicker(1, index, modelData.col)
                            }
                        }
                    }
                }
            }
        }

        // Software Real-time Multi-Color Flow Palette
        GroupBox {
            title: "软件实时多色流光队列"
            Layout.fillWidth: true
            visible: appController.rgbMode === 6

            ColumnLayout {
                anchors.fill: parent
                spacing: 12

                Flow {
                    Layout.fillWidth: true
                    spacing: 10

                    Repeater {
                        model: appController.softwarePalette
                        Rectangle {
                            width: 52; height: 36; radius: 8
                            color: modelData
                            border.color: "#888"

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.openPicker(2, index, modelData)
                            }

                            ToolButton {
                                anchors.top: parent.top
                                anchors.right: parent.right
                                width: 18; height: 18
                                padding: 0
                                text: "×"
                                visible: appController.softwarePalette.length > 2
                                onClicked: appController.removeSoftwarePaletteColor(index)
                            }
                        }
                    }

                    Button {
                        text: "+ 添加颜色"
                        height: 36
                        enabled: appController.softwarePalette.length < 12
                        onClicked: root.openPicker(3, 0, "#00FF9D")
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Label { text: "流动速度"; Layout.preferredWidth: 80 }
                    Slider {
                        Layout.fillWidth: true
                        from: 1; to: 100; stepSize: 1
                        value: appController.softwareSpeed
                        onMoved: appController.setSoftwareSpeed(Math.round(value))
                    }
                    Label { text: appController.softwareSpeed + "%"; Layout.preferredWidth: 42 }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Label { text: "刷新帧率"; Layout.preferredWidth: 80 }
                    Slider {
                        Layout.fillWidth: true
                        from: 5; to: 30; stepSize: 1
                        value: appController.softwareFps
                        onMoved: appController.setSoftwareFps(Math.round(value))
                    }
                    Label { text: appController.softwareFps + " FPS"; Layout.preferredWidth: 48 }
                }
            }
        }

        // Brightness, hardware speed & wave direction
        GroupBox {
            title: "亮度与动画参数"
            Layout.fillWidth: true
            visible: appController.rgbMode !== 0

            ColumnLayout {
                anchors.fill: parent
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    Label { text: "亮度"; Layout.preferredWidth: 80 }
                    Slider {
                        Layout.fillWidth: true
                        from: 0; to: 100; stepSize: 1
                        value: appController.rgbBrightness
                        onMoved: appController.setRgbBrightness(Math.round(value))
                    }
                    Label { text: appController.rgbBrightness + "%"; Layout.preferredWidth: 44 }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: appController.rgbMode === 2 || appController.rgbMode === 3 || appController.rgbMode === 5
                    Label { text: "周期速度"; Layout.preferredWidth: 80 }
                    Slider {
                        Layout.fillWidth: true
                        from: 1000; to: 20000; stepSize: 250
                        value: appController.rgbSpeedMs
                        onMoved: appController.setRgbSpeedMs(Math.round(value))
                    }
                    Label { text: (appController.rgbSpeedMs / 1000).toFixed(1) + " s"; Layout.preferredWidth: 44 }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: appController.rgbMode === 5
                    Label { text: "波浪方向"; Layout.preferredWidth: 80 }
                    Button {
                        checkable: true
                        checked: appController.waveDirection === 0
                        highlighted: checked
                        text: "从左到右 →"
                        onClicked: appController.setWaveDirection(0)
                    }
                    Button {
                        checkable: true
                        checked: appController.waveDirection === 1
                        highlighted: checked
                        text: "← 从右到左"
                        onClicked: appController.setWaveDirection(1)
                    }
                }
            }
        }

        Item { Layout.fillHeight: true }
    }
}

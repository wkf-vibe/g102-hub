import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    clip: true
    contentWidth: availableWidth

    ColumnLayout {
        width: root.availableWidth
        spacing: 20

        ColumnLayout {
            spacing: 4
            Label {
                text: "灵敏度 (DPI) 与回报率"
                font.pixelSize: 20
                font.bold: true
            }
            Label {
                text: "支持最多 5 个板载 DPI 档位（200–8000，步进 50）。自动紧缩数组，确保物理 DPI 切换键正常工作。"
                font.pixelSize: 12
                opacity: 0.7
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }

        // DPI stages list
        GroupBox {
            title: "DPI 档位 (" + appController.dpiLevels.length + " / 5)"
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 12

                Repeater {
                    model: appController.dpiLevels

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        RadioButton {
                            checked: index === appController.activeDpiIndex
                            text: "档位 " + (index + 1)
                            onClicked: appController.setActiveDpiIndex(index)
                        }

                        Slider {
                            Layout.fillWidth: true
                            from: 200
                            to: 8000
                            stepSize: 50
                            value: modelData
                            onMoved: appController.setDpiLevel(index, Math.round(value / 50) * 50)
                        }

                        SpinBox {
                            from: 200
                            to: 8000
                            stepSize: 50
                            editable: true
                            value: modelData
                            onValueModified: appController.setDpiLevel(index, value)
                        }

                        ToolButton {
                            text: index === appController.defaultDpiIndex ? "★ 默认" : "☆ 设默认"
                            onClicked: appController.setDefaultDpiIndex(index)
                        }

                        ToolButton {
                            text: "删除"
                            enabled: appController.dpiLevels.length > 1
                            onClicked: appController.removeDpiLevel(index)
                        }
                    }
                }

                RowLayout {
                    Button {
                        text: "+ 添加 DPI 档位"
                        enabled: appController.dpiLevels.length < 5
                        onClicked: appController.addDpiLevel(1200)
                    }
                    Item { Layout.fillWidth: true }
                    Label {
                        text: "提示：点击左侧单选圆点可立即实时体验该档位 DPI"
                        font.pixelSize: 11
                        opacity: 0.65
                    }
                }
            }
        }

        // Report Rate
        GroupBox {
            title: "USB 回报率 (Polling Rate)"
            Layout.fillWidth: true

            RowLayout {
                anchors.fill: parent
                spacing: 12

                Repeater {
                    model: [125, 250, 500, 1000]
                    Button {
                        Layout.fillWidth: true
                        checkable: true
                        checked: appController.reportRateHz === modelData
                        highlighted: checked
                        text: modelData + " Hz"
                        onClicked: appController.setReportRateHz(modelData)
                    }
                }
            }
        }

        Item { Layout.fillHeight: true }
    }
}

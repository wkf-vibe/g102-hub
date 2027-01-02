import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import "components"
import "pages"

ApplicationWindow {
    id: window
    width: 1120
    height: 740
    minimumWidth: 960
    minimumHeight: 640
    visible: false
    title: "G102 Hub — Logitech G102 LIGHTSYNC"

    // Automatically follow KDE Plasma Breeze light/dark palette & accent color
    SystemPalette { id: sysPal; colorGroup: SystemPalette.Active }

    property int currentTab: 0
    readonly property color bgColor: sysPal.window
    readonly property color cardColor: sysPal.base
    readonly property color altCardColor: sysPal.alternateBase
    readonly property color textColor: sysPal.windowText
    readonly property color accentColor: sysPal.highlight
    readonly property color borderColor: Qt.rgba(sysPal.windowText.r, sysPal.windowText.g, sysPal.windowText.b, 0.12)

    color: bgColor

    onVisibleChanged: appController.setWindowVisible(visible)

    onClosing: function(close) {
        // Minimize to KDE system tray instead of exiting
        close.accepted = false;
        window.hide();
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Left navigation rail (G HUB style structure + KDE Breeze surface)
        Rectangle {
            Layout.preferredWidth: 230
            Layout.fillHeight: true
            color: altCardColor

            Rectangle {
                anchors.right: parent.right
                width: 1
                height: parent.height
                color: borderColor
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12

                // Brand header
                ColumnLayout {
                    spacing: 2
                    Label {
                        text: "G102 HUB"
                        font.pixelSize: 20
                        font.bold: true
                        font.letterSpacing: 1.5
                        color: accentColor
                    }
                    Label {
                        text: "LIGHTSYNC 原生控制端"
                        font.pixelSize: 11
                        opacity: 0.65
                        color: textColor
                    }
                }

                // G HUB-style Dual Mode Switch (Software Live Mode vs Onboard Memory Mode)
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: modeCol.implicitHeight + 16
                    radius: 10
                    color: cardColor
                    border.color: borderColor

                    ColumnLayout {
                        id: modeCol
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 6

                        Label {
                            text: "工作模式"
                            font.pixelSize: 10
                            opacity: 0.65
                            color: textColor
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Button {
                                Layout.fillWidth: true
                                checkable: true
                                checked: !appController.onboardMemoryMode
                                highlighted: checked
                                text: "软件实时"
                                font.pixelSize: 12
                                onClicked: appController.onboardMemoryMode = false
                            }
                            Button {
                                Layout.fillWidth: true
                                checkable: true
                                checked: appController.onboardMemoryMode
                                highlighted: checked
                                text: "板载内存"
                                font.pixelSize: 12
                                onClicked: appController.onboardMemoryMode = true
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            text: appController.onboardMemoryMode
                                  ? "读取板载 Flash，退出软件也生效"
                                  : "RGB / DPI / 改键与宏全部实时生效"
                            font.pixelSize: 10
                            opacity: 0.65
                            color: textColor
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Active profile quick selector
                Rectangle {
                    Layout.fillWidth: true
                    height: 62
                    radius: 10
                    color: cardColor
                    border.color: borderColor

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 2

                        Label {
                            text: "当前预设"
                            font.pixelSize: 10
                            opacity: 0.6
                            color: textColor
                        }
                        ComboBox {
                            id: profileCombo
                            Layout.fillWidth: true
                            model: appController.profiles
                            textRole: "name"
                            currentIndex: {
                                for (var i = 0; i < appController.profiles.length; ++i) {
                                    if (appController.profiles[i].id === appController.activeProfileId) return i;
                                }
                                return 0;
                            }
                            onActivated: function(idx) {
                                if (idx >= 0 && idx < appController.profiles.length) {
                                    appController.selectProfile(appController.profiles[idx].id, true);
                                }
                            }
                        }
                    }
                }

                // Navigation items
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { title: "灵敏度 (DPI)", subtitle: "档位与回报率" },
                            { title: "LIGHTSYNC 灯光", subtitle: "三区 RGB 与流光引擎" },
                            { title: "按键与宏", subtitle: "6 键映射与板载宏" },
                            { title: "预设与自动化", subtitle: "KDE 窗口切换与自启" }
                        ]

                        Rectangle {
                            Layout.fillWidth: true
                            height: 50
                            radius: 10
                            color: currentTab === index
                                   ? Qt.rgba(accentColor.r, accentColor.g, accentColor.b, 0.18)
                                   : (navHover.containsMouse ? Qt.rgba(textColor.r, textColor.g, textColor.b, 0.06) : "transparent")
                            border.color: currentTab === index ? accentColor : "transparent"
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 10

                                Rectangle {
                                    width: 4
                                    height: 22
                                    radius: 2
                                    color: currentTab === index ? accentColor : "transparent"
                                }
                                ColumnLayout {
                                    spacing: 1
                                    Label {
                                        text: modelData.title
                                        font.pixelSize: 13
                                        font.bold: currentTab === index
                                        color: textColor
                                    }
                                    Label {
                                        text: modelData.subtitle
                                        font.pixelSize: 10
                                        opacity: 0.6
                                        color: textColor
                                    }
                                }
                            }

                            MouseArea {
                                id: navHover
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: currentTab = index
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                // Device firmware card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: devCol.implicitHeight + 16
                    radius: 10
                    color: cardColor
                    border.color: borderColor

                    ColumnLayout {
                        id: devCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 4

                        RowLayout {
                            spacing: 6
                            Rectangle {
                                width: 8; height: 8; radius: 4
                                color: appController.connected ? "#22C55E" : "#EF4444"
                            }
                            Label {
                                text: appController.connected ? "设备已连接" : "设备未连接"
                                font.bold: true
                                font.pixelSize: 12
                                color: textColor
                            }
                        }
                        Label {
                            text: "固件: " + appController.firmwareVersion
                            font.pixelSize: 11
                            opacity: 0.65
                            color: textColor
                        }
                        Button {
                            Layout.fillWidth: true
                            text: "重新检测设备"
                            onClicked: appController.reconnectDevice()
                        }
                    }
                }

                // Primary onboard write CTA
                Button {
                    Layout.fillWidth: true
                    height: 40
                    highlighted: appController.onboardMemoryMode
                    text: appController.onboardMemoryMode ? "写入板载内存" : "同步备份到板载"
                    font.bold: true
                    onClicked: appController.applyActiveProfileToHardware(true)
                }
            }
        }

        // Right main workspace: Interactive G102 Canvas + Active Page
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 18
                spacing: 18

                // Interactive Mouse Showcase (always visible on the left of the workspace)
                MouseCanvas {
                    id: mouseShowcase
                    Layout.preferredWidth: 310
                    Layout.fillHeight: true
                    selectedButton: currentTab === 2 ? appController.selectedButtonIndex : -1
                    onButtonClicked: function(idx) {
                        if (currentTab !== 2) {
                            currentTab = 2;
                        }
                    }
                }

                // Active configuration panel
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 14
                    color: cardColor
                    border.color: borderColor

                    StackLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        currentIndex: currentTab

                        SensitivityPage {}
                        LightingPage {}
                        AssignmentsPage {}
                        ProfilesPage {}
                    }
                }
            }

            // Bottom status bar
            Rectangle {
                Layout.fillWidth: true
                height: 30
                color: altCardColor

                Rectangle {
                    anchors.top: parent.top
                    width: parent.width
                    height: 1
                    color: borderColor
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16

                    Label {
                        text: appController.statusMessage.length > 0 ? appController.statusMessage : "就绪"
                        font.pixelSize: 11
                        opacity: 0.8
                        color: textColor
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Label {
                        visible: appController.lastActiveWindow.length > 0
                        text: "当前窗口: " + appController.lastActiveWindow
                        font.pixelSize: 11
                        opacity: 0.65
                        color: textColor
                    }
                }
            }
        }
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    clip: true
    contentWidth: availableWidth

    ColumnLayout {
        width: root.availableWidth
        spacing: 18

        ColumnLayout {
            spacing: 4
            Label {
                text: "本地预设与 KDE 自动化"
                font.pixelSize: 20
                font.bold: true
            }
            Label {
                text: "支持保存无限套预设，并通过轻量 KWin 6 脚本在切换游戏或软件窗口时自动下发对应配置。"
                font.pixelSize: 12
                opacity: 0.7
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }

        // Profiles list + creation
        GroupBox {
            title: "预设管理"
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        id: newProfileInput
                        Layout.fillWidth: true
                        placeholderText: "输入新预设名称（例如：CS2 竞技 / 日常办公）"
                    }
                    Button {
                        highlighted: true
                        text: "+ 新建预设"
                        onClicked: {
                            if (newProfileInput.text.trim().length > 0) {
                                appController.createProfile(newProfileInput.text);
                                newProfileInput.text = "";
                            }
                        }
                    }
                }

                Repeater {
                    model: appController.profiles
                    Rectangle {
                        Layout.fillWidth: true
                        height: 44
                        radius: 8
                        color: modelData.isActive ? Qt.rgba(0, 0.7, 1, 0.14) : Qt.rgba(0.5, 0.5, 0.5, 0.08)

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 8

                            Label {
                                text: modelData.name + (modelData.isDefault ? "  (回落默认)" : "")
                                font.bold: modelData.isActive
                                Layout.fillWidth: true
                            }
                            Button {
                                text: modelData.isActive ? "使用中" : "切换"
                                enabled: !modelData.isActive
                                onClicked: appController.selectProfile(modelData.id, true)
                            }
                            Button {
                                text: "设为默认"
                                enabled: !modelData.isDefault
                                onClicked: appController.setDefaultProfile(modelData.id)
                            }
                            Button {
                                text: "删除"
                                enabled: appController.profiles.length > 1
                                onClicked: appController.deleteProfile(modelData.id)
                            }
                        }
                    }
                }
            }
        }

        // Active window matchers for current profile
        GroupBox {
            title: "「" + appController.activeProfileName + "」绑定的应用窗口 (KWin resourceClass)"
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        id: matcherInput
                        Layout.fillWidth: true
                        placeholderText: "输入窗口类名（如 firefox、code、steam_app_730）"
                    }
                    Button {
                        text: "添加规则"
                        onClicked: {
                            if (matcherInput.text.trim().length > 0) {
                                appController.addAppMatcher(matcherInput.text);
                                matcherInput.text = "";
                            }
                        }
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: appController.activeAppMatchers
                        Rectangle {
                            height: 30
                            width: chipRow.implicitWidth + 16
                            radius: 15
                            color: Qt.rgba(0, 0.7, 1, 0.16)

                            Row {
                                id: chipRow
                                anchors.centerIn: parent
                                spacing: 6
                                Label { text: modelData; anchors.verticalCenter: parent.verticalCenter }
                                ToolButton {
                                    text: "×"
                                    padding: 2
                                    onClicked: appController.removeAppMatcher(index)
                                }
                            }
                        }
                    }
                }
            }
        }

        // System integration switches
        GroupBox {
            title: "系统集成"
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 8

                Switch {
                    text: "启用 KDE Wayland 活跃窗口自动切换预设"
                    checked: appController.autoSwitchEnabled
                    onToggled: appController.autoSwitchEnabled = checked
                }

                Label {
                    text: appController.kwinScriptInstalled
                          ? "✓ 配套 KWin 6 窗口监听脚本已安装"
                          : "⚠ 尚未安装 KWin 6 脚本，请运行 ./packaging/install.sh 一键启用"
                    font.pixelSize: 12
                    opacity: 0.8
                }

                Switch {
                    text: "开机自启（后台最小化驻留 KDE 系统托盘）"
                    checked: appController.autostartEnabled
                    onToggled: appController.autostartEnabled = checked
                }
            }
        }

        Item { Layout.fillHeight: true }
    }
}

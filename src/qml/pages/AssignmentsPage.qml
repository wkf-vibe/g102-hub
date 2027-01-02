import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    clip: true
    contentWidth: availableWidth

    readonly property var currentButton: (appController.selectedButtonIndex >= 0 && appController.selectedButtonIndex < appController.buttons.length)
                                         ? appController.buttons[appController.selectedButtonIndex]
                                         : null
    readonly property var keyList: appController.commonKeyboardKeys()
    readonly property var mediaList: appController.commonMediaKeys()

    function syncEditorControls() {
        if (!currentButton) return;
        actionTypeCombo.currentIndex = currentButton.type;
        modCtrl.checked = (currentButton.modifiers & 1) !== 0;
        modShift.checked = (currentButton.modifiers & 2) !== 0;
        modAlt.checked = (currentButton.modifiers & 4) !== 0;
        modMeta.checked = (currentButton.modifiers & 8) !== 0;
        if (currentButton.type === 1) {
            for (var i = 0; i < keyList.length; ++i) {
                if (keyList[i].code === currentButton.code) {
                    keyCombo.currentIndex = i;
                    break;
                }
            }
        }
    }

    onCurrentButtonChanged: syncEditorControls()

    ColumnLayout {
        width: root.availableWidth
        spacing: 16

        ColumnLayout {
            spacing: 4
            Label {
                text: "按键分配与实时宏编辑器"
                font.pixelSize: 20
                font.bold: true
            }
            Label {
                text: appController.onboardMemoryMode
                      ? "当前为板载内存模式：修改完成后点击左下角「写入板载内存」固化到硬件。"
                      : (appController.softwareInputRunning
                         ? "✓ 软件实时改键与宏引擎运行中：任意按键映射与宏（含按住循环 / 开关循环）修改后立即生效，无需写入板载。"
                         : ("⚠ 软件实时引擎未启动：" + appController.softwareInputError))
                font.pixelSize: 12
                opacity: 0.8
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }

        // 6-button quick selector pills
        GridLayout {
            Layout.fillWidth: true
            columns: 3
            columnSpacing: 8
            rowSpacing: 8

            Repeater {
                model: appController.buttons
                Button {
                    Layout.fillWidth: true
                    checkable: true
                    checked: appController.selectedButtonIndex === index
                    highlighted: checked
                    text: modelData.slotName + "\n[" + modelData.label + "]"
                    onClicked: appController.selectedButtonIndex = index
                }
            }
        }

        // Empty state hint when no button is selected yet
        GroupBox {
            visible: currentButton === null
            Layout.fillWidth: true

            Label {
                anchors.fill: parent
                text: "请点击左侧鼠标示意图或上方任意按键槽位开始自定义绑定。"
                opacity: 0.7
                wrapMode: Text.WordWrap
            }
        }

        // Action editor for selected button
        GroupBox {
            visible: currentButton !== null
            title: currentButton ? ("编辑：" + currentButton.slotName) : "编辑按键"
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 12

                Label {
                    visible: !appController.onboardMemoryMode && appController.selectedButtonIndex === 5
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    font.pixelSize: 12
                    opacity: 0.8
                    text: "提示：软件实时模式下，第 6 键（DPI 键）默认保持固件 DPI 切换；如需将其重映射为其他快捷键或宏，修改后请点击左下角写入板载内存并在板载模式下使用。"
                }

                RowLayout {
                    Layout.fillWidth: true
                    Label { text: "绑定类型：" }
                    ComboBox {
                        id: actionTypeCombo
                        Layout.fillWidth: true
                        model: ["鼠标按键", "键盘按键 / 组合键", "媒体控制", "DPI / 特殊功能", "板载顺序宏", "禁用 (NOOP)"]
                        currentIndex: currentButton ? currentButton.type : 0
                        onActivated: function(idx) {
                            if (idx === 5) {
                                appController.setButtonBinding(appController.selectedButtonIndex, 5, 0, 0, "已禁用");
                            } else if (idx === 4) {
                                appController.setButtonBinding(appController.selectedButtonIndex, 4, 0, 0, "板载宏");
                            }
                        }
                    }
                    Button {
                        text: "恢复默认"
                        onClicked: appController.resetButtonToDefault(appController.selectedButtonIndex)
                    }
                }

                // 0: Mouse button options
                RowLayout {
                    visible: actionTypeCombo.currentIndex === 0
                    spacing: 8
                    Repeater {
                        model: [
                            { code: 1, name: "左键" },
                            { code: 2, name: "右键" },
                            { code: 3, name: "中键" },
                            { code: 4, name: "后退" },
                            { code: 5, name: "前进" }
                        ]
                        Button {
                            text: modelData.name
                            highlighted: currentButton && currentButton.type === 0 && currentButton.code === modelData.code
                            onClicked: appController.setButtonBinding(appController.selectedButtonIndex, 0, modelData.code, 0, modelData.name)
                        }
                    }
                }

                // 1: Keyboard key + modifiers
                ColumnLayout {
                    visible: actionTypeCombo.currentIndex === 1
                    Layout.fillWidth: true
                    spacing: 8

                    RowLayout {
                        spacing: 12
                        CheckBox { id: modCtrl; text: "Ctrl"; checked: currentButton ? ((currentButton.modifiers & 1) !== 0) : false }
                        CheckBox { id: modShift; text: "Shift"; checked: currentButton ? ((currentButton.modifiers & 2) !== 0) : false }
                        CheckBox { id: modAlt; text: "Alt"; checked: currentButton ? ((currentButton.modifiers & 4) !== 0) : false }
                        CheckBox { id: modMeta; text: "Super"; checked: currentButton ? ((currentButton.modifiers & 8) !== 0) : false }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        ComboBox {
                            id: keyCombo
                            Layout.fillWidth: true
                            model: root.keyList
                            textRole: "name"
                        }
                        Button {
                            highlighted: true
                            text: "应用组合键"
                            onClicked: {
                                var mods = (modCtrl.checked ? 1 : 0) | (modShift.checked ? 2 : 0) | (modAlt.checked ? 4 : 0) | (modMeta.checked ? 8 : 0);
                                var k = root.keyList[keyCombo.currentIndex];
                                var lbl = (modCtrl.checked ? "Ctrl+" : "") + (modShift.checked ? "Shift+" : "") + (modAlt.checked ? "Alt+" : "") + (modMeta.checked ? "Super+" : "") + k.name;
                                appController.setButtonBinding(appController.selectedButtonIndex, 1, k.code, mods, lbl);
                            }
                        }
                    }
                }

                // 2: Media keys
                Flow {
                    visible: actionTypeCombo.currentIndex === 2
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: root.mediaList
                        Button {
                            text: modelData.name
                            highlighted: currentButton && currentButton.type === 2 && currentButton.code === modelData.code
                            onClicked: appController.setButtonBinding(appController.selectedButtonIndex, 2, modelData.code, 0, modelData.name)
                        }
                    }
                }

                // 3: Special DPI / Profile functions
                Flow {
                    visible: actionTypeCombo.currentIndex === 3
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: [
                            { code: 3, name: "DPI 循环" },
                            { code: 1, name: "DPI +" },
                            { code: 2, name: "DPI -" },
                            { code: 4, name: "默认 DPI" },
                            { code: 5, name: "DPI 狙击降速" },
                            { code: 6, name: "切换板载配置" }
                        ]
                        Button {
                            text: modelData.name
                            highlighted: currentButton && currentButton.type === 3 && currentButton.code === modelData.code
                            onClicked: appController.setButtonBinding(appController.selectedButtonIndex, 3, modelData.code, 0, modelData.name)
                        }
                    }
                }

                // 4: Visual Macro Editor (supports live software trigger modes & onboard playback)
                ColumnLayout {
                    visible: actionTypeCombo.currentIndex === 4
                    Layout.fillWidth: true
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Label { text: "触发方式：" }
                        Repeater {
                            model: [
                                { id: 0, name: "单次执行" },
                                { id: 1, name: "按住循环" },
                                { id: 2, name: "开关循环" }
                            ]
                            Button {
                                checkable: true
                                checked: currentButton && currentButton.macroTrigger === modelData.id
                                highlighted: checked
                                text: modelData.name
                                onClicked: appController.setMacroTriggerMode(appController.selectedButtonIndex, modelData.id)
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        ComboBox {
                            id: macroStepType
                            model: ["按键 (按下+弹起)", "鼠标点击", "等待延迟 (ms)"]
                        }
                        ComboBox {
                            id: macroKeyCombo
                            visible: macroStepType.currentIndex === 0
                            model: root.keyList
                            textRole: "name"
                        }
                        ComboBox {
                            id: macroMouseCombo
                            visible: macroStepType.currentIndex === 1
                            model: ["左键", "右键", "中键", "后退", "前进"]
                        }
                        SpinBox {
                            id: macroDelaySpin
                            from: 10; to: 5000; stepSize: 10; value: 30
                            editable: true
                        }
                        Button {
                            highlighted: true
                            text: "+ 添加步骤"
                            onClicked: {
                                if (macroStepType.currentIndex === 0) {
                                    var k = root.keyList[macroKeyCombo.currentIndex];
                                    appController.addMacroStep(appController.selectedButtonIndex, 0, k.code, 0, macroDelaySpin.value);
                                } else if (macroStepType.currentIndex === 1) {
                                    appController.addMacroStep(appController.selectedButtonIndex, 3, macroMouseCombo.currentIndex + 1, 0, macroDelaySpin.value);
                                } else {
                                    appController.addMacroStep(appController.selectedButtonIndex, 4, 0, 0, macroDelaySpin.value);
                                }
                            }
                        }
                        Button {
                            text: "清空"
                            onClicked: appController.clearMacroSteps(appController.selectedButtonIndex)
                        }
                    }

                    // Macro timeline list
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Repeater {
                            model: currentButton ? currentButton.macroSteps : []
                            Rectangle {
                                Layout.fillWidth: true
                                height: 34
                                radius: 6
                                color: Qt.rgba(0.5, 0.5, 0.5, 0.1)

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 6

                                    Label {
                                        text: "#" + (index + 1)
                                        font.bold: true
                                        Layout.preferredWidth: 28
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        text: {
                                            if (modelData.type === 4) return "延迟 " + modelData.delayMs + " ms";
                                            if (modelData.type === 3) return "鼠标按键 " + modelData.code + " 点击 (" + modelData.delayMs + " ms)";
                                            return "键盘 HID 0x" + modelData.code.toString(16).toUpperCase() + " (" + modelData.delayMs + " ms)";
                                        }
                                    }
                                    ToolButton {
                                        text: "↑"
                                        enabled: index > 0
                                        onClicked: appController.moveMacroStep(appController.selectedButtonIndex, index, index - 1)
                                    }
                                    ToolButton {
                                        text: "↓"
                                        enabled: currentButton && index < currentButton.macroSteps.length - 1
                                        onClicked: appController.moveMacroStep(appController.selectedButtonIndex, index, index + 1)
                                    }
                                    ToolButton {
                                        text: "删除"
                                        onClicked: appController.removeMacroStep(appController.selectedButtonIndex, index)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        Item { Layout.fillHeight: true }
    }
}

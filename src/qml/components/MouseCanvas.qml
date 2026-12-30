import QtQuick
import QtQuick.Controls

Item {
    id: root

    property color zone0: appController.previewZone0
    property color zone1: appController.previewZone1
    property color zone2: appController.previewZone2
    property int selectedButton: appController.selectedButtonIndex
    property bool interactiveButtons: true
    property var buttonsModel: appController.buttons

    signal buttonClicked(int index)

    onZone0Changed: mouseCanvas.requestPaint()
    onZone1Changed: mouseCanvas.requestPaint()
    onZone2Changed: mouseCanvas.requestPaint()
    onSelectedButtonChanged: mouseCanvas.requestPaint()

    // Dark high-contrast showcase pedestal so RGB preview pops in both KDE Light and Dark themes
    Rectangle {
        anchors.fill: parent
        radius: 16
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#151922" }
            GradientStop { position: 1.0; color: "#0D1017" }
        }
        border.color: Qt.rgba(1, 1, 1, 0.08)
        border.width: 1

        // Subtle ambient glow behind the mouse matching active RGB zones
        Rectangle {
            width: 240
            height: 240
            radius: 120
            anchors.centerIn: parent
            anchors.verticalCenterOffset: 24
            opacity: 0.16
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: root.zone0 }
                GradientStop { position: 0.5; color: root.zone1 }
                GradientStop { position: 1.0; color: root.zone2 }
            }
        }

        Canvas {
            id: mouseCanvas
            width: 260
            height: 340
            anchors.centerIn: parent

            onPaint: {
                var ctx = getContext("2d");
                ctx.reset();
                ctx.clearRect(0, 0, width, height);

                var cx = width / 2;
                var cy = height / 2;

                // 1. Mouse outer body (G102 classic egg silhouette)
                ctx.save();
                ctx.beginPath();
                ctx.moveTo(cx, 28);
                ctx.bezierCurveTo(cx + 68, 28, cx + 82, 92, cx + 76, 178);
                ctx.bezierCurveTo(cx + 72, 266, cx + 50, 314, cx, 314);
                ctx.bezierCurveTo(cx - 50, 314, cx - 72, 266, cx - 76, 178);
                ctx.bezierCurveTo(cx - 82, 92, cx - 68, 28, cx, 28);
                ctx.closePath();

                var bodyGrad = ctx.createLinearGradient(cx - 75, 30, cx + 75, 310);
                bodyGrad.addColorStop(0.0, "#2B313E");
                bodyGrad.addColorStop(0.5, "#1E232D");
                bodyGrad.addColorStop(1.0, "#171B23");
                ctx.fillStyle = bodyGrad;
                ctx.fill();
                ctx.lineWidth = 2.0;
                ctx.strokeStyle = "#3E4657";
                ctx.stroke();

                // 2. Left & right button split seam
                ctx.beginPath();
                ctx.moveTo(cx, 29);
                ctx.lineTo(cx, 146);
                ctx.moveTo(cx - 74, 146);
                ctx.quadraticCurveTo(cx, 158, cx + 74, 146);
                ctx.lineWidth = 1.6;
                ctx.strokeStyle = "#10131A";
                ctx.stroke();

                // Highlight selected primary button (0=Left, 1=Right)
                if (root.selectedButton === 0) {
                    ctx.beginPath();
                    ctx.moveTo(cx - 2, 31);
                    ctx.bezierCurveTo(cx - 65, 31, cx - 77, 88, cx - 73, 144);
                    ctx.quadraticCurveTo(cx - 35, 150, cx - 2, 145);
                    ctx.closePath();
                    ctx.fillStyle = Qt.rgba(0, 0.82, 1.0, 0.22);
                    ctx.fill();
                    ctx.strokeStyle = "#00D2FF";
                    ctx.lineWidth = 1.8;
                    ctx.stroke();
                } else if (root.selectedButton === 1) {
                    ctx.beginPath();
                    ctx.moveTo(cx + 2, 31);
                    ctx.bezierCurveTo(cx + 65, 31, cx + 77, 88, cx + 73, 144);
                    ctx.quadraticCurveTo(cx + 35, 150, cx + 2, 145);
                    ctx.closePath();
                    ctx.fillStyle = Qt.rgba(0, 0.82, 1.0, 0.22);
                    ctx.fill();
                    ctx.strokeStyle = "#00D2FF";
                    ctx.lineWidth = 1.8;
                    ctx.stroke();
                }

                // 3. Scroll wheel (Button 2)
                ctx.beginPath();
                ctx.roundedRect(cx - 10, 56, 20, 44, 9, 9);
                ctx.fillStyle = root.selectedButton === 2 ? "#00D2FF" : "#11141B";
                ctx.fill();
                ctx.lineWidth = 1.8;
                ctx.strokeStyle = root.selectedButton === 2 ? "#7AEBFF" : "#4A5468";
                ctx.stroke();

                // 4. DPI button (Button 5)
                ctx.beginPath();
                ctx.roundedRect(cx - 7, 112, 14, 22, 6, 6);
                ctx.fillStyle = root.selectedButton === 5 ? "#00D2FF" : "#2D3443";
                ctx.fill();
                ctx.lineWidth = 1.5;
                ctx.strokeStyle = root.selectedButton === 5 ? "#7AEBFF" : "#556078";
                ctx.stroke();

                // 5. Left side buttons: Forward (4, upper) & Back (3, lower)
                ctx.beginPath();
                ctx.roundedRect(cx - 81, 128, 8, 30, 4, 4);
                ctx.fillStyle = root.selectedButton === 4 ? "#00D2FF" : "#3A4254";
                ctx.fill();

                ctx.beginPath();
                ctx.roundedRect(cx - 81, 164, 8, 30, 4, 4);
                ctx.fillStyle = root.selectedButton === 3 ? "#00D2FF" : "#3A4254";
                ctx.fill();

                // 6. Signature G102 LIGHTSYNC 3-zone U-shaped RGB strip
                var stripGrad = ctx.createLinearGradient(cx - 64, 220, cx + 64, 220);
                stripGrad.addColorStop(0.0, root.zone0.toString());
                stripGrad.addColorStop(0.5, root.zone1.toString());
                stripGrad.addColorStop(1.0, root.zone2.toString());

                // Outer glow pass
                ctx.beginPath();
                ctx.moveTo(cx - 63, 200);
                ctx.bezierCurveTo(cx - 60, 272, cx - 36, 302, cx, 302);
                ctx.bezierCurveTo(cx + 36, 302, cx + 60, 272, cx + 63, 200);
                ctx.lineCap = "round";
                ctx.lineWidth = 12;
                ctx.strokeStyle = stripGrad;
                ctx.globalAlpha = 0.28;
                ctx.stroke();

                // Crisp core light strip
                ctx.globalAlpha = 1.0;
                ctx.lineWidth = 5;
                ctx.strokeStyle = stripGrad;
                ctx.stroke();

                // 7. Logitech "G" logo illuminated by center zone color
                ctx.beginPath();
                ctx.arc(cx, 232, 16, 0.25 * Math.PI, 1.85 * Math.PI);
                ctx.lineWidth = 4.2;
                ctx.lineCap = "round";
                ctx.strokeStyle = root.zone1.toString();
                ctx.stroke();
                ctx.beginPath();
                ctx.moveTo(cx + 2, 232);
                ctx.lineTo(cx + 15, 232);
                ctx.lineTo(cx + 15, 241);
                ctx.stroke();

                ctx.restore();
            }

            // Clickable button hotspots
            MouseArea {
                anchors.fill: parent
                enabled: root.interactiveButtons
                cursorShape: Qt.PointingHandCursor
                onClicked: function(mouse) {
                    var cx = width / 2;
                    var x = mouse.x;
                    var y = mouse.y;
                    var hit = -1;
                    // Side Forward (4)
                    if (x >= cx - 88 && x <= cx - 64 && y >= 122 && y <= 160) hit = 4;
                    // Side Back (3)
                    else if (x >= cx - 88 && x <= cx - 64 && y > 160 && y <= 200) hit = 3;
                    // Scroll Wheel (2)
                    else if (x >= cx - 14 && x <= cx + 14 && y >= 50 && y <= 104) hit = 2;
                    // DPI Button (5)
                    else if (x >= cx - 12 && x <= cx + 12 && y >= 106 && y <= 140) hit = 5;
                    // Left Button (0)
                    else if (x < cx && y >= 28 && y <= 150) hit = 0;
                    // Right Button (1)
                    else if (x >= cx && y >= 28 && y <= 150) hit = 1;

                    if (hit >= 0) {
                        appController.selectedButtonIndex = hit;
                        root.buttonClicked(hit);
                    }
                }
            }
        }

        // Caption pill at bottom of showcase
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 12
            height: 26
            width: captionRow.implicitWidth + 24
            radius: 13
            color: Qt.rgba(1, 1, 1, 0.08)

            Row {
                id: captionRow
                anchors.centerIn: parent
                spacing: 8

                Rectangle {
                    width: 8; height: 8; radius: 4
                    anchors.verticalCenter: parent.verticalCenter
                    color: appController.connected ? "#22C55E" : "#EF4444"
                }
                Label {
                    text: appController.connected
                          ? (appController.deviceName + "  ·  " + appController.reportRateHz + " Hz")
                          : "未检测到 G102 LIGHTSYNC"
                    color: "#E2E8F0"
                    font.pixelSize: 12
                }
            }
        }
    }
}

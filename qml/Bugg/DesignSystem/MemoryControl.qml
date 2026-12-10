import QtQuick
import QtQuick.Layouts

// 一个分配滑块；预算由原生环境服务给出，页面不另算物理上限。
ColumnLayout {
    id: root
    objectName: "memoryControl"
    property bool automatic: true
    property int memoryMB: 4096
    property int automaticMemoryMB: 1024
    property int totalMB: 0
    property int availableMB: 0
    property int maximumMB: 1024
    readonly property int allocationMB: Math.min(maximumMB, automatic ? automaticMemoryMB : memoryMB)
    readonly property int usableMB: Math.max(0, Math.min(totalMB, availableMB))
    readonly property int usedMB: totalMB - usableMB
    readonly property int remainingMB: Math.max(0, usableMB - allocationMB)
    signal automaticEdited(bool value)
    signal memoryEdited(int value)
    spacing: 16
    ColumnLayout {
        objectName: "memoryBreakdown"
        Layout.fillWidth: true
        visible: root.totalMB > 0
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            UiText {
                Layout.fillWidth: true
                text: qsTr("总内存 %1 GiB").arg((root.totalMB / 1024).toFixed(1))
                font.weight: Font.DemiBold
                font.pixelSize: 13
            }
            UiText {
                text: qsTr("当前可用 %1 GiB").arg((root.usableMB / 1024).toFixed(1))
                color: DesignTokens.muted
                font.pixelSize: 12
            }
        }

        Rectangle {
            objectName: "memoryBreakdownBar"
            Layout.fillWidth: true
            implicitHeight: 10
            radius: height / 2
            color: DesignTokens.controlBorder
            Rectangle {
                width: parent.width * root.usedMB / Math.max(1, root.totalMB)
                height: parent.height
                visible: width > 0
                color: DesignTokens.neutralMuted
                topLeftRadius: parent.radius
                bottomLeftRadius: parent.radius
                topRightRadius: root.usableMB === 0 ? parent.radius : 0
                bottomRightRadius: topRightRadius
            }
            Rectangle {
                x: parent.width * root.usedMB / Math.max(1, root.totalMB)
                width: parent.width * (root.usableMB - root.remainingMB) / Math.max(1, root.totalMB)
                height: parent.height
                visible: width > 0
                color: DesignTokens.neutralAccent
                topLeftRadius: root.usedMB === 0 ? parent.radius : 0
                bottomLeftRadius: topLeftRadius
                topRightRadius: root.remainingMB === 0 ? parent.radius : 0
                bottomRightRadius: topRightRadius
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: 10
            Repeater {
                model: [
                    {
                        label: qsTr("系统及应用已用"),
                        mb: root.usedMB,
                        color: DesignTokens.neutralMuted
                    },
                    {
                        label: qsTr("游戏计划分配"),
                        mb: root.allocationMB,
                        color: DesignTokens.neutralAccent
                    },
                    {
                        label: qsTr("分配后剩余"),
                        mb: root.remainingMB,
                        color: DesignTokens.controlBorder
                    }
                ]
                Row {
                    required property var modelData
                    spacing: 5
                    Rectangle {
                        width: 8
                        height: 8
                        radius: 2
                        anchors.verticalCenter: parent.verticalCenter
                        color: parent.modelData.color
                    }
                    UiText {
                        text: qsTr("%1 %2 GiB").arg(parent.modelData.label).arg((parent.modelData.mb / 1024).toFixed(1))
                        font.pixelSize: 12
                    }
                }
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        CheckOption {
            objectName: "automaticMemoryOption"
            Layout.fillWidth: true
            text: qsTr("自动分配内存")
            checked: root.automatic
            onToggled: root.automaticEdited(checked)
        }
        InputField {
            objectName: "memoryValueField"
            Layout.preferredWidth: 90
            visible: !root.automatic
            text: (root.allocationMB / 1024).toFixed(2).replace(/0+$/, "").replace(/\.$/, "")
            inputMethodHints: Qt.ImhFormattedNumbersOnly
            validator: DoubleValidator {
                bottom: 0.5
                top: root.maximumMB / 1024
                decimals: 2
                locale: "C"
            }
            onEditingFinished: {
                if (acceptableInput)
                    root.memoryEdited(Math.min(root.maximumMB, Math.max(512, Math.round(Number(text) * 1024 / 256) * 256)));
                text = Qt.binding(() => (root.allocationMB / 1024).toFixed(2).replace(/0+$/, "").replace(/\.$/, ""));
            }
        }
        UiText {
            visible: root.automatic
            text: (root.allocationMB / 1024).toFixed(1)
            font.pixelSize: 21
            font.weight: Font.DemiBold
        }
        UiText {
            text: "GiB"
            color: DesignTokens.muted
            font.pixelSize: 12
        }
    }
    ValueSlider {
        objectName: "memorySlider"
        Layout.fillWidth: true
        visible: !root.automatic
        from: 512
        to: Math.max(768, root.maximumMB)
        stepSize: 256
        value: root.allocationMB
        enabled: !root.automatic && root.maximumMB > 512
        onEdited: value => root.memoryEdited(Math.min(root.maximumMB, Math.round(value)))
        Accessible.name: qsTr("游戏内存")
    }
    UiText {
        visible: !root.automatic
        Layout.alignment: Qt.AlignRight
        text: qsTr("可分配上限 %1 GiB").arg((root.maximumMB / 1024).toFixed(1))
        color: DesignTokens.muted
        font.pixelSize: 12
    }
}

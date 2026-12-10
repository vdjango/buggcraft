import QtQuick
import QtQuick.Window
import QtQuick.Dialogs
import Bugg.DesignSystem

Window {
    id: root

    // Startup-only native dialogs. C++ owns path validation and service construction.
    // Inputs: initial folder/explanation; outputs: accepted URL or cancellation via finished.
    property url initialFolder
    property string explanation
    property bool requestDirectory: true
    property bool accepted: false
    property url selectedDirectory

    signal finished

    width: 1
    height: 1
    opacity: 0
    visible: true
    flags: Qt.Tool | Qt.FramelessWindowHint

    MessageDialog {
        id: explanationDialog
        objectName: "storageExplanation"
        title: qsTr("选择 Bugg 数据文件夹")
        text: root.explanation
        buttons: MessageDialog.Ok

        onAccepted: {
            if (root.requestDirectory)
                folderDialog.open();
            else
                root.finished();
        }
        onRejected: root.finished()
    }

    DirectoryPicker {
        id: folderDialog
        objectName: "storageFolderPicker"
        title: qsTr("选择有写入权限的文件夹")
        currentFolder: root.initialFolder

        onDirectoryChosen: path => {
            root.selectedDirectory = path;
            root.accepted = true;
            root.finished();
        }
        onRejected: root.finished()
    }

    Component.onCompleted: explanationDialog.open()
}

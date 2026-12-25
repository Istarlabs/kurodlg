// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.ki18n as KI18n
import org.kde.kirigami as Kirigami

import net.kurokyuu.istar
import net.kurokyuu.kurodlg

/// `--file forms.toml --configure`: the profiles of a form file, one at a time, with their fields and presets.
/// Every edit goes straight into the controller; the window only reads it back by path.
QQC2.ApplicationWindow {
    id: window

    required property ConfigController controller

    readonly property var typeNames: controller.typeNames
    property int current: controller.profileNames.length > 0 ? 0 : -1
    readonly property string base: String(current)
    readonly property var fields: at(base + ".fields") ?? []
    property bool closeConfirmed: false

    // Called by id rather than as a bare i18n(): inside a Repeater's delegate the model's data object is the
    // context object, and it hides the KLocalizedQmlContext main() put on the root context.
    KI18n.KI18nContext {
        id: translations
    }

    /// The left column of a card's grid.
    component RowLabel: QQC2.Label {
        Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
    }

    /// The node at `path` of the controller's tree. Reading `profiles` is what makes a binding that calls this
    /// depend on every edit.
    function at(path: string): var {
        let node = controller.profiles;

        for (const key of path.split(".")) {
            if (node === undefined || node === null) {
                return undefined;
            }

            node = node[key];
        }

        return node;
    }

    function count(path: string): int {
        const list = at(path);
        return list ? list.length : 0;
    }

    function profileLabel(name: string): string {
        return name.length > 0 ? name : translations.i18n("(top level)");
    }

    Shortcut {
        id: saveKey

        sequences: [StandardKey.Save]
        enabled: window.controller.modified
        onActivated: window.controller.save()
    }

    title: translations.i18n("Form profiles – %1", controller.fileName)
    width: Kirigami.Units.gridUnit * 40
    height: Kirigami.Units.gridUnit * 38
    minimumWidth: Kirigami.Units.gridUnit * 28
    minimumHeight: Kirigami.Units.gridUnit * 20
    visible: true

    onClosing: close => {
        if (controller.modified && !closeConfirmed) {
            close.accepted = false;
            unsavedDialog.open();
        }
    }

    header: QQC2.ToolBar {
        RowLayout {
            anchors.fill: parent

            QQC2.ComboBox {
                Layout.fillWidth: true
                enabled: count > 0
                model: window.controller.profileNames.map(name => window.profileLabel(name))
                currentIndex: window.current
                // A new list of names, as after a rename, puts it back to the first one.
                onModelChanged: currentIndex = Qt.binding(() => window.current)
                onActivated: index => window.current = index
            }

            QQC2.ToolButton {
                icon.name: "list-add"
                text: translations.i18n("New")
                onClicked: nameDialog.ask("new", "")
            }

            QQC2.ToolButton {
                icon.name: "edit-copy"
                text: translations.i18n("Duplicate")
                enabled: window.current >= 0
                onClicked: nameDialog.ask("duplicate", window.controller.profileNames[window.current] + "-copy")
            }

            QQC2.ToolButton {
                icon.name: "edit-rename"
                text: translations.i18n("Rename")
                enabled: window.current >= 0
                onClicked: nameDialog.ask("rename", window.controller.profileNames[window.current])
            }

            QQC2.ToolButton {
                icon.name: "edit-delete"
                text: translations.i18n("Delete")
                enabled: window.current >= 0
                onClicked: deleteDialog.open()
            }

            QQC2.ToolSeparator {}

            QQC2.ToolButton {
                icon.name: "document-preview"
                text: translations.i18n("Preview")
                enabled: window.current >= 0
                onClicked: window.controller.preview(window.current)
            }

            QQC2.ToolButton {
                icon.name: "document-save"
                text: translations.i18n("Save")
                enabled: window.controller.modified
                onClicked: window.controller.save()
                QQC2.ToolTip.text: translations.i18nc("%1 is a key", "Save (%1)", saveKey.nativeText)
                QQC2.ToolTip.visible: hovered
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Position.Header
            type: Kirigami.MessageType.Warning
            visible: window.controller.hasComments
            text: translations.i18n("This file has comments. Saving rewrites it without them; the original is kept as %1.bak.",
                       window.controller.fileName)
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Position.Header
            type: Kirigami.MessageType.Error
            visible: window.controller.error.length > 0
            text: window.controller.error
        }

        Kirigami.InlineMessage {
            id: previewMessage

            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Position.Header
            type: Kirigami.MessageType.Information
            showCloseButton: true
            text: translations.i18n("The preview printed:\n%1", window.controller.previewOutput)

            Connections {
                target: window.controller

                function onPreviewOutputChanged(): void {
                    previewMessage.visible = true;
                }
            }
        }

        Kirigami.PlaceholderMessage {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: window.current < 0
            icon.name: "document-new"
            text: translations.i18n("No profiles yet")
            explanation: translations.i18n("A profile is one form: its fields, and the presets of its combos.")
            helpfulAction: Kirigami.Action {
                icon.name: "list-add"
                text: translations.i18n("New profile")
                onTriggered: nameDialog.ask("new", "")
            }
        }

        QQC2.ScrollView {
            id: scroll

            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: window.current >= 0

            ColumnLayout {
                width: scroll.availableWidth
                spacing: Kirigami.Units.largeSpacing

                Kirigami.FormLayout {
                    Layout.fillWidth: true
                    Layout.margins: Kirigami.Units.largeSpacing

                    Repeater {
                        model: [
                            { key: "form", label: translations.i18n("Text above the fields:"), hint: "" },
                            { key: "title", label: translations.i18n("Window title:"), hint: "" },
                            { key: "icon", label: translations.i18n("Icon:"), hint: "video-x-generic" },
                            { key: "size", label: translations.i18n("Size:"), hint: "640x420" },
                        ]

                        delegate: QQC2.TextField {
                            required property var modelData

                            Kirigami.FormData.label: modelData.label
                            placeholderText: modelData.hint
                            text: window.at(window.base + "." + modelData.key) ?? ""
                            onTextEdited: window.controller.set(window.base + "." + modelData.key, text)
                        }
                    }
                }

                RowLayout {
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.largeSpacing

                    Kirigami.Heading {
                        Layout.fillWidth: true
                        level: 2
                        text: translations.i18n("Fields")
                    }

                    QQC2.Button {
                        icon.name: "list-add"
                        text: translations.i18n("Add field")
                        onClicked: window.controller.append(window.base + ".fields")
                    }
                }

                Repeater {
                    model: window.count(window.base + ".fields")

                    delegate: QQC2.Frame {
                        id: fieldCard

                        required property int index

                        readonly property string path: window.base + ".fields." + index
                        readonly property var field: window.at(path) ?? ({})

                        function setKey(key: string, value: var): void {
                            window.controller.set(path + "." + key, value);
                        }

                        Layout.fillWidth: true
                        Layout.leftMargin: Kirigami.Units.largeSpacing
                        Layout.rightMargin: Kirigami.Units.largeSpacing

                        contentItem: ColumnLayout {
                            RowLayout {
                                Kirigami.Heading {
                                    Layout.fillWidth: true
                                    level: 4
                                    text: fieldCard.field.name || translations.i18n("New field")
                                }

                                QQC2.ToolButton {
                                    icon.name: "go-up"
                                    display: QQC2.AbstractButton.IconOnly
                                    text: translations.i18n("Move up")
                                    enabled: fieldCard.index > 0
                                    onClicked: window.controller.move(fieldCard.path, -1)
                                    QQC2.ToolTip.text: text
                                    QQC2.ToolTip.visible: hovered
                                }

                                QQC2.ToolButton {
                                    icon.name: "go-down"
                                    display: QQC2.AbstractButton.IconOnly
                                    text: translations.i18n("Move down")
                                    enabled: fieldCard.index < window.fields.length - 1
                                    onClicked: window.controller.move(fieldCard.path, 1)
                                    QQC2.ToolTip.text: text
                                    QQC2.ToolTip.visible: hovered
                                }

                                QQC2.ToolButton {
                                    icon.name: "edit-delete"
                                    display: QQC2.AbstractButton.IconOnly
                                    text: translations.i18n("Remove field")
                                    onClicked: window.controller.remove(fieldCard.path)
                                    QQC2.ToolTip.text: text
                                    QQC2.ToolTip.visible: hovered
                                }
                            }

                            // A grid with its own labels rather than a Kirigami.FormLayout: the form layout reads
                            // FormData.label while a delegate is still being built, before the names in this file
                            // resolve, and a label computed then stays empty.
                            GridLayout {
                                Layout.fillWidth: true
                                Layout.maximumWidth: Kirigami.Units.gridUnit * 30
                                columns: 2
                                columnSpacing: Kirigami.Units.largeSpacing

                                RowLabel {
                                    text: translations.i18n("Name:")
                                }

                                QQC2.TextField {
                                    Layout.fillWidth: true
                                    placeholderText: translations.i18n("what the value is printed under")
                                    text: fieldCard.field.name ?? ""
                                    onTextEdited: fieldCard.setKey("name", text)
                                }

                                RowLabel {
                                    text: translations.i18n("Type:")
                                }

                                QQC2.ComboBox {
                                    model: window.typeNames
                                    currentIndex: window.typeNames.indexOf(fieldCard.field.type)
                                    onActivated: index => fieldCard.setKey("type", window.typeNames[index])
                                }

                                RowLabel {
                                    text: translations.i18n("Label:")
                                }

                                QQC2.TextField {
                                    Layout.fillWidth: true
                                    placeholderText: fieldCard.field.name ?? ""
                                    text: fieldCard.field.label ?? ""
                                    onTextEdited: fieldCard.setKey("label", text)
                                }

                                RowLabel {
                                    Layout.alignment: Qt.AlignRight | Qt.AlignTop
                                    Layout.topMargin: Kirigami.Units.smallSpacing
                                    visible: fieldCard.field.type === "combo"
                                    text: translations.i18n("Choices:")
                                }

                                // One row per choice. A row left empty is dropped when the file is written.
                                ColumnLayout {
                                    id: choiceList

                                    readonly property string path: fieldCard.path + ".choices"

                                    Layout.fillWidth: true
                                    visible: fieldCard.field.type === "combo"

                                    Repeater {
                                        id: choiceRows

                                        model: window.count(choiceList.path)

                                        delegate: RowLayout {
                                            id: choiceRow

                                            required property int index

                                            QQC2.TextField {
                                                id: choiceField

                                                Layout.fillWidth: true
                                                placeholderText: translations.i18n("Choice %1", choiceRow.index + 1)
                                                text: (fieldCard.field.choices ?? [])[choiceRow.index] ?? ""
                                                onTextEdited: window.controller.set(choiceList.path + "." + choiceRow.index,
                                                                                    text)
                                                // Enter goes on to a new choice, as in a list being typed.
                                                onAccepted: choiceList.add()
                                                Component.onCompleted: if (choiceList.focusLast
                                                                           && choiceRow.index === choiceRows.count - 1) {
                                                    choiceList.focusLast = false;
                                                    forceActiveFocus();
                                                }
                                            }

                                            QQC2.ToolButton {
                                                icon.name: "list-remove"
                                                display: QQC2.AbstractButton.IconOnly
                                                text: translations.i18n("Remove choice")
                                                onClicked: window.controller.remove(choiceList.path + "." + choiceRow.index)
                                                QQC2.ToolTip.text: text
                                                QQC2.ToolTip.visible: hovered
                                            }
                                        }
                                    }

                                    /// Set by add(), so the row it creates takes the keyboard.
                                    property bool focusLast: false

                                    function add(): void {
                                        focusLast = true;
                                        window.controller.append(path);
                                    }

                                    QQC2.Button {
                                        icon.name: "list-add"
                                        text: translations.i18n("Add choice")
                                        onClicked: choiceList.add()
                                    }
                                }

                                RowLabel {
                                    // A checkbox carries its own text.
                                    text: fieldCard.field.type === "check" ? "" : translations.i18n("Default:")
                                }

                                Loader {
                                    Layout.fillWidth: true

                                    sourceComponent: {
                                        switch (fieldCard.field.type) {
                                        case "check":
                                            return defaultCheck;
                                        case "combo":
                                            return defaultCombo;
                                        case "int":
                                            return defaultNumber;
                                        }

                                        return defaultText;
                                    }
                                }

                                RowLabel {
                                    visible: fieldCard.field.type === "int"
                                    text: translations.i18n("Minimum:")
                                }

                                QQC2.SpinBox {
                                    visible: fieldCard.field.type === "int"
                                    editable: true
                                    from: -999999
                                    to: 999999
                                    value: fieldCard.field.min ?? 0
                                    onValueModified: fieldCard.setKey("min", value)
                                }

                                RowLabel {
                                    visible: fieldCard.field.type === "int"
                                    text: translations.i18n("Maximum:")
                                }

                                QQC2.SpinBox {
                                    visible: fieldCard.field.type === "int"
                                    editable: true
                                    from: -999999
                                    to: 999999
                                    value: fieldCard.field.max ?? 100
                                    onValueModified: fieldCard.setKey("max", value)
                                }
                            }

                            Component {
                                id: defaultCheck

                                QQC2.CheckBox {
                                    text: translations.i18n("Ticked by default")
                                    checked: ["on", "true", "1"].includes(fieldCard.field.default)
                                    onToggled: fieldCard.setKey("default", checked ? "on" : "off")
                                }
                            }

                            Component {
                                id: defaultCombo

                                QQC2.ComboBox {
                                    readonly property var choices: (fieldCard.field.choices ?? []).filter(choice => choice.length > 0)

                                    model: choices
                                    currentIndex: Math.max(0, choices.indexOf(fieldCard.field.default))
                                    onActivated: index => fieldCard.setKey("default", choices[index])
                                }
                            }

                            Component {
                                id: defaultNumber

                                QQC2.SpinBox {
                                    editable: true
                                    from: fieldCard.field.min ?? 0
                                    to: fieldCard.field.max ?? 100
                                    value: parseInt(fieldCard.field.default) || from
                                    onValueModified: fieldCard.setKey("default", String(value))
                                }
                            }

                            Component {
                                id: defaultText

                                QQC2.TextField {
                                    placeholderText: {
                                        switch (fieldCard.field.type) {
                                        case "date":
                                            return translations.i18n("YYYY-MM-DD, empty for today");
                                        case "file":
                                        case "dir":
                                            return translations.i18n("~/ is your home folder");
                                        }

                                        return "";
                                    }
                                    text: fieldCard.field.default ?? ""
                                    onTextEdited: fieldCard.setKey("default", text)
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.largeSpacing

                    Kirigami.Heading {
                        Layout.fillWidth: true
                        level: 2
                        text: translations.i18n("Presets")
                    }

                    QQC2.Button {
                        icon.name: "list-add"
                        text: translations.i18n("Add preset")
                        enabled: window.fields.some(field => field.type === "combo")
                        onClicked: window.controller.append(window.base + ".presets")
                    }
                }

                QQC2.Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.largeSpacing
                    wrapMode: Text.Wrap
                    opacity: 0.7
                    text: translations.i18n("Picking a choice in a combo sets other fields to the values listed here.")
                }

                Repeater {
                    model: window.count(window.base + ".presets")

                    delegate: QQC2.Frame {
                        id: presetCard

                        required property int index

                        readonly property string path: window.base + ".presets." + index
                        readonly property var preset: window.at(path) ?? ({})
                        readonly property var combos: window.fields.filter(field => field.type === "combo")
                        readonly property var combo: combos.find(field => field.name === preset.field)
                        readonly property var choices: (combo?.choices ?? []).filter(choice => choice.length > 0)
                        readonly property var others: window.fields.filter(field => field.name !== preset.field)
                                                                   .map(field => field.name)

                        Layout.fillWidth: true
                        Layout.leftMargin: Kirigami.Units.largeSpacing
                        Layout.rightMargin: Kirigami.Units.largeSpacing

                        contentItem: ColumnLayout {
                            RowLayout {
                                QQC2.Label {
                                    text: translations.i18n("Picking")
                                }

                                QQC2.ComboBox {
                                    model: presetCard.choices
                                    currentIndex: presetCard.choices.indexOf(presetCard.preset.choice)
                                    onActivated: index => window.controller.set(presetCard.path + ".choice",
                                                                                 presetCard.choices[index])
                                }

                                QQC2.Label {
                                    text: translations.i18n("in")
                                }

                                QQC2.ComboBox {
                                    model: presetCard.combos.map(field => field.name)
                                    currentIndex: model.indexOf(presetCard.preset.field)
                                    onActivated: index => window.controller.set(presetCard.path + ".field", model[index])
                                }

                                QQC2.Label {
                                    Layout.fillWidth: true
                                    text: translations.i18n("sets:")
                                }

                                QQC2.ToolButton {
                                    icon.name: "edit-delete"
                                    display: QQC2.AbstractButton.IconOnly
                                    text: translations.i18n("Remove preset")
                                    onClicked: window.controller.remove(presetCard.path)
                                    QQC2.ToolTip.text: text
                                    QQC2.ToolTip.visible: hovered
                                }
                            }

                            Repeater {
                                model: window.count(presetCard.path + ".values")

                                delegate: RowLayout {
                                    id: valueRow

                                    required property int index

                                    readonly property string path: presetCard.path + ".values." + index
                                    readonly property var assignment: window.at(path) ?? ({})

                                    Layout.leftMargin: Kirigami.Units.gridUnit

                                    QQC2.ComboBox {
                                        model: presetCard.others
                                        currentIndex: presetCard.others.indexOf(valueRow.assignment.name)
                                        onActivated: index => window.controller.set(valueRow.path + ".name",
                                                                                     presetCard.others[index])
                                    }

                                    QQC2.Label {
                                        text: "="
                                    }

                                    QQC2.TextField {
                                        Layout.fillWidth: true
                                        placeholderText: translations.i18n("value, as the form prints it")
                                        text: valueRow.assignment.value ?? ""
                                        onTextEdited: window.controller.set(valueRow.path + ".value", text)
                                    }

                                    QQC2.ToolButton {
                                        icon.name: "list-remove"
                                        display: QQC2.AbstractButton.IconOnly
                                        text: translations.i18n("Remove value")
                                        onClicked: window.controller.remove(valueRow.path)
                                        QQC2.ToolTip.text: text
                                        QQC2.ToolTip.visible: hovered
                                    }
                                }
                            }

                            QQC2.Button {
                                Layout.leftMargin: Kirigami.Units.gridUnit
                                icon.name: "list-add"
                                text: translations.i18n("Add value")
                                onClicked: window.controller.append(presetCard.path + ".values")
                            }
                        }
                    }
                }

                Item {
                    Layout.preferredHeight: Kirigami.Units.largeSpacing
                }
            }
        }
    }

    Kirigami.PromptDialog {
        id: nameDialog

        property string mode

        function ask(newMode: string, name: string): void {
            mode = newMode;
            nameField.text = name;
            open();
            nameField.forceActiveFocus();
        }

        title: mode === "rename" ? translations.i18n("Rename profile") : mode === "duplicate" ? translations.i18n("Duplicate profile")
                                                                                 : translations.i18n("New profile")
        subtitle: translations.i18n("Dots nest a profile, as in dolphin.audio; --profile takes this name. Leave it empty for the file's top level.")
        standardButtons: Kirigami.Dialog.NoButton
        customFooterActions: [
            Kirigami.Action {
                icon.name: "dialog-ok-apply"
                text: nameDialog.mode === "rename" ? translations.i18n("Rename") : nameDialog.mode === "duplicate" ? translations.i18n("Duplicate")
                                                                                                                 : translations.i18n("Create")
                onTriggered: nameDialog.accept()
            },
            Kirigami.Action {
                icon.name: "dialog-cancel"
                text: translations.i18n("Cancel")
                onTriggered: nameDialog.reject()
            }
        ]

        onAccepted: {
            let index = -1;

            if (mode === "rename") {
                index = window.controller.renameProfile(window.current, nameField.text);
            } else {
                index = window.controller.addProfile(nameField.text, mode === "duplicate" ? window.current : -1);
            }

            if (index >= 0) {
                window.current = index;
            }
        }

        QQC2.TextField {
            id: nameField

            onAccepted: nameDialog.accept()
        }
    }

    ConfirmDialog {
        id: deleteDialog

        title: translations.i18n("Delete profile")
        subtitle: window.current >= 0
                  ? translations.i18n("Delete the profile \"%1\" with its fields and presets?",
                         window.profileLabel(window.controller.profileNames[window.current] ?? ""))
                  : ""
        verb: translations.i18n("Delete")
        verbIcon: "edit-delete"

        onAccepted: {
            window.controller.remove(String(window.current));
            window.current = Math.min(window.current, window.controller.profileNames.length - 1);
        }
    }

    Kirigami.PromptDialog {
        id: unsavedDialog

        title: translations.i18n("Unsaved changes")
        subtitle: translations.i18n("Save the changes to %1 before closing?", window.controller.fileName)
        standardButtons: Kirigami.Dialog.Save | Kirigami.Dialog.Discard | Kirigami.Dialog.Cancel

        onAccepted: {
            if (window.controller.save()) {
                window.closeConfirmed = true;
                window.close();
            }
        }

        onDiscarded: {
            window.closeConfirmed = true;
            window.close();
        }
    }
}

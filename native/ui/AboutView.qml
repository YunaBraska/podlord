import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "AboutQuotes.js" as AboutQuotes

ColumnLayout {
    id: about
    objectName: "aboutContent"
    Layout.minimumWidth: 0
    spacing: 10
    property string linkError: ""
    property int quoteIndex: -1
    readonly property var quotes: AboutQuotes.quotes
    function rotateQuote() {
        let next = Math.floor(Math.random() * quotes.length)
        if (next === quoteIndex) next = (next + 1) % quotes.length
        quoteIndex = next
    }
    onVisibleChanged: if (visible) rotateQuote()

    function openLink(url) { linkError = Qt.openUrlExternally(url) ? "" : "The browser could not open this link. Please try again explicitly." }
    component LinkButton: IconButton {
        glyph: ""
        showText: true
        font.bold: true
        required property var modelData
        objectName: "about" + modelData.id; text: modelData.text
        Accessible.description: "Open " + modelData.url + " in the external browser"
        onClicked: about.openLink(modelData.url)
        tipText: modelData.url; wantsTip: hovered || activeFocus
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 16
        Image { objectName: "aboutLogo"; Layout.preferredWidth: 96; Layout.preferredHeight: 96; source: "qrc:/podlord/brand-logo.png"; sourceSize.width: 192; sourceSize.height: 192; fillMode: Image.PreserveAspectFit; asynchronous: true; Accessible.ignored: true }
        ColumnLayout {
            Layout.fillWidth: true; Layout.minimumWidth: 0
            SelectableText { Layout.fillWidth: true; Layout.minimumWidth: 0; text: "PODLORD"; font.pixelSize: workspace.textSizes.title; font.bold: true; color: workspace.appearanceColors.accent }
            SelectableText { objectName: "aboutTagline"; Layout.fillWidth: true; text: workspace.uiText["about.tagline"]; font.italic: true; wrapMode: Text.Wrap; color: workspace.appearanceColors.muted }
            SelectableText { objectName: "settingsVersion"; Layout.fillWidth: true; text: workspace.uiText["about.version"].replace("{0}", Qt.application.version); textFormat: Text.PlainText; wrapMode: Text.Wrap; color: workspace.appearanceColors.muted }
        }
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        implicitHeight: aboutQuote.implicitHeight + 24
        color: workspace.appearanceColors.inset
        border.color: workspace.appearanceColors.border
        border.width: 1
        radius: 2
        SelectableText {
            id: aboutQuote
            objectName: "aboutQuote"
            x: 12
            y: 12
            width: parent.width - 24
            text: about.quoteIndex < 0 ? "" : about.quotes[about.quoteIndex]
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font.italic: true
        }
    }
    SelectableText { objectName: "aboutUpdateStatus"; Layout.fillWidth: true; text: workspace.releaseUpdates.state.status; textFormat: Text.PlainText; wrapMode: Text.Wrap; color: workspace.releaseUpdates.state.error ? workspace.appearanceColors.danger : workspace.appearanceColors.muted }
    Flow {
        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6
        IconButton { glyph: ""; showText: true; font.bold: true; objectName: "aboutCheckUpdates"; text: "Check for updates"; visible: workspace.releaseUpdates.state.enabled; enabled: !workspace.releaseUpdates.state.busy; Accessible.description: "Explicit anonymous release check; automatic checks run once a week"; onClicked: workspace.releaseUpdates.checkNow() }
        IconButton { glyph: "Download"; showText: true; font.bold: true; objectName: "aboutDownloadUpdate"; visible: workspace.releaseUpdates.state.available; text: workspace.uiText["update.availableStatus"].replace("{0}", workspace.releaseUpdates.state.latestVersion); Accessible.name: "Download compatible native update"; onClicked: workspace.releaseUpdates.openDownload(); tipText: workspace.uiText["update.downloadTip"].replace("{0}", workspace.releaseUpdates.state.latestVersion).replace("{1}", Qt.application.version); wantsTip: hovered || activeFocus }
        IconButton { glyph: ""; showText: true; font.bold: true; objectName: "aboutReleasePage"; visible: workspace.releaseUpdates.state.releaseUrl !== ""; text: "Release notes"; Accessible.description: "Open the verified project release page; does not install software"; onClicked: workspace.releaseUpdates.openRelease() }
    }
    SelectableText { objectName: "aboutUpdateCheckedAt"; Layout.fillWidth: true; visible: workspace.releaseUpdates.state.lastCheckedAt !== ""; text: workspace.uiText["update.lastChecked"] + ": " + workspace.displayDateTime(workspace.releaseUpdates.state.lastCheckedAt); textFormat: Text.PlainText; wrapMode: Text.Wrap; color: workspace.appearanceColors.muted }
    SelectableText { visible: workspace.donationLinks.length > 0; text: workspace.uiText["about.supportHeading"]; font.bold: true; color: workspace.appearanceColors.accent }
    Flow {
        visible: workspace.donationLinks.length > 0
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        spacing: 6
        Repeater {
            model: about.visible ? workspace.donationLinks : []
            LinkButton {}
        }
    }
    SelectableText { text: workspace.uiText["about.projectHeading"]; font.bold: true; color: workspace.appearanceColors.accent }
    Flow {
        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6
        Repeater {
            model: about.visible ? [
                {id: "Star", text: workspace.uiText["about.starRepo"], url: "https://github.com/YunaBraska/podlord/stargazers"},
                {id: "Installation", text: workspace.uiText["about.installationOptions"], url: "https://yunabraska.github.io/podlord/install.html"},
                {id: "Project", text: workspace.uiText["about.githubRepo"], url: "https://github.com/YunaBraska/podlord"},
                {id: "Issues", text: workspace.uiText["about.createIssue"], url: "https://github.com/YunaBraska/podlord/issues/new"},
                {id: "Privacy", text: workspace.uiText["about.privacyPolicy"], url: "https://yunabraska.github.io/podlord/privacy.html"}
            ] : []
            LinkButton {}
        }
    }
    Flow {
        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6
        IconButton { glyph: ""; showText: true; font.bold: true; objectName: "aboutLicense"; text: "License"; Accessible.name: "Podlord MIT license"; onClicked: { licenseDialog.title = "Podlord license"; licenseText.text = workspace.applicationLicense(); licenseDialog.open() } }
        IconButton { glyph: ""; showText: true; font.bold: true; objectName: "aboutDependencyNotices"; text: "Third-party notices"; Accessible.name: "Read complete bundled dependency license texts"; onClicked: { licenseDialog.title = "Third-party notices"; licenseText.text = workspace.dependencyNotices(); licenseDialog.open() } }
    }
    SelectableText { Layout.fillWidth: true; text: "Qt, FFmpeg, OpenSSL, yaml-cpp and libvterm retain their own licenses. Podlord's license does not replace their distribution obligations."; textFormat: Text.PlainText; wrapMode: Text.Wrap; color: workspace.appearanceColors.muted }

    SelectableText { objectName: "aboutLinkError"; Layout.fillWidth: true; visible: text !== ""; text: about.linkError; textFormat: Text.PlainText; wrapMode: Text.Wrap; color: workspace.appearanceColors.danger }
    ModalDialog {
        id: licenseDialog
        objectName: "aboutLicenseDialog"
        parent: Overlay.overlay
        title: "Podlord license"
        modal: true
        width: Math.min(640, parent ? parent.width - 24 : 640)
        height: Math.min(420, parent ? parent.height - 24 : 420)
        x: parent ? Math.round((parent.width - width) / 2) : 0
        y: parent ? Math.round((parent.height - height) / 2) : 0
        header: DialogHeader { dialog: licenseDialog }
        onClosed: licenseText.clear()
        contentItem: ScrollView {
            objectName: "aboutLicenseScroll"
            TextArea { id: licenseText; objectName: "aboutLicenseText"; readOnly: true; selectByMouse: true; wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText; font.family: workspace.monospaceFamily; Accessible.name: licenseDialog.title }
        }
    }
}

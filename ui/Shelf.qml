import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Files

Item {
    id: shelfView
    signal read(var book)
    property alias scrollPosition: grid.contentY
    property string section: "All Books"
    property string group: ""
    property string order: "category"
    property bool descending: false
    property var selection: []
    property var chosen: ({})
    property bool compact: width < 860
    property bool drawerOpen: false
    readonly property bool quotes: section === "Highlights"
    readonly property bool rows: prefs.listMode || quotes
    readonly property var sorts: ["title","author","added","opened","progress","category"]
    readonly property var sortNames: ["Title","Author","Date added","Last opened","Progress","Category"]
    function updateView() {
        selection = []
        catalog.filter(section,group,search.text,order,descending)
        grid.positionViewAtBeginning()
    }
    function navigate(name, value) {
        if (name !== section && (name === "All Books" || order === "category")) {
            order = name === "All Books" ? "category" : "added"
            descending = order === "added"
        }
        section = name
        group = value || ""
        search.clear()
        drawerOpen = false
        updateView()
    }
    function sortBy(key) {
        descending = order === key ? !descending : !["title","author","category"].includes(key)
        order = key
        updateView()
    }
    function toggle(id) {
        selection = selection.includes(id) ? selection.filter(v => v !== id) : selection.concat(id)
    }
    function change(fields) {
        catalog.edit(selection, fields)
        selection = []
    }
    function details(book) {
        chosen = book
        titleField.text = book.title
        authorField.text = book.author || ""
        publisher.text = book.publisher || ""
        year.text = book.year || ""
        tags.text = book.tags.join(", ")
        categoryField.text = book.category || ""
        editor.open()
    }
    function editShelf(oldName) {
        collectionDialog.previous = oldName
        collectionName.text = oldName
        collectionDialog.open()
        collectionName.forceActiveFocus()
        collectionName.selectAll()
    }
    Shortcut { sequence: "Ctrl+O"; enabled: shelfView.visible && !catalog.importing; onActivated: picker.open() }
    Shortcut { sequence: "Ctrl+F"; enabled: shelfView.visible; onActivated: { search.forceActiveFocus(); search.selectAll() } }
    Shortcut { sequence: "Escape"; enabled: shelfView.visible && (selection.length || drawerOpen || search.text)
        onActivated: { selection = []; drawerOpen = false; search.clear() } }
    component Line: Label {
        textFormat: Text.PlainText
        elide: Text.ElideRight
        width: parent.width
    }
    component Nav: ItemDelegate {
        id: nav
        property string iconName
        property string category: text
        property string value: ""
        property bool active: shelfView.section === category && shelfView.group === value
        width: parent.width
        height: 38
        onClicked: navigate(category,value)
        background: Rectangle {
            radius: 7
            color: nav.active ? palette.alternateBase : nav.hovered ? palette.midlight : "transparent"
            border.color: nav.visualFocus ? palette.highlight : "transparent"
        }
        contentItem: RowLayout {
            spacing: 11
            Glyph { name: nav.iconName; visible: !!name; ink: nav.active ? palette.highlight : palette.placeholderText; implicitWidth: 18; implicitHeight: 18 }
            Label { text: nav.text; textFormat: Text.PlainText; elide: Text.ElideRight; Layout.fillWidth: true
                    font.weight: nav.active ? Font.DemiBold : Font.Normal; color: nav.active ? palette.highlight : palette.text }
            Label { visible: nav.category === "All Books"; text: catalog.total; color: palette.placeholderText; font.pixelSize: 12 }
            Tool {
                visible: nav.category === "collections" && (nav.hovered || nav.active || visualFocus)
                implicitWidth: 24; implicitHeight: 26; symbol: "more"; hint: "Manage collection"
                onClicked: { manage.collection = nav.value; manage.popup(this,0,height) }
            }
        }
    }
    component GroupTitle: RowLayout {
        id: heading
        property string label
        property bool expanded: true
        width: parent.width
        height: 48
        Tool {
            text: heading.label
            symbol: heading.expanded ? "down" : "next"
            iconSize: 14
            tint: palette.placeholderText
            onClicked: heading.expanded = !heading.expanded
        }
        Item { Layout.fillWidth: true }
        Tool { visible: heading.label === "Collections"; symbol: "plus"; iconSize: 16; hint: "New collection"; onClicked: editShelf("") }
    }
    Rectangle {
        anchors.fill: parent
        visible: compact && drawerOpen
        z: 2
        color: "#50000000"
        MouseArea { anchors.fill: parent; onClicked: drawerOpen=false }
    }
    Rectangle {
        id: sidebar
        z: 3
        width: visible ? 224 : 0
        height: parent.height
        visible: compact ? drawerOpen : prefs.sidebar
        color: palette.base
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 12
            RowLayout {
                Layout.leftMargin: 10
                Layout.preferredHeight: 42
                spacing: 11
                Image { source: "qrc:/packaging/library.svg"; sourceSize: Qt.size(32,32) }
                Label { text: "Library"; font.family: "Liberation Serif"; font.bold: true; font.pixelSize: 25 }
            }
            Flickable {
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                contentHeight: navigation.height
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                Column {
                    id: navigation
                    width: parent.width
                    spacing: 2
                    Repeater {
                        model: ["All Books","Unread","Reading","Finished","Favorites","Highlights"]
                        Nav { required property string modelData; required property int index
                            text: modelData; iconName: ["books","bookmark","open","check","heart","mark"][index] }
                    }
                    Item { height: 14; width: 1 }
                    Rectangle { width: parent.width; height: 1; color: palette.mid }
                    GroupTitle { id: collectionsTitle; label: "Collections" }
                    Repeater { model: collectionsTitle.expanded ? catalog.collections : []
                        Nav { required property string modelData; text: modelData; category: "collections"; value: modelData; iconName: "folder" } }
                    GroupTitle { id: tagTitle; label: "Tags"; visible: catalog.tags.length > 0 }
                    Repeater { model: tagTitle.expanded ? catalog.tags : []
                        Nav { required property string modelData; text: modelData; category: "tags"; value: modelData; iconName: "tag" } }
                    GroupTitle { id: authorTitle; label: "Authors"; expanded: false; visible: catalog.authors.length > 0 }
                    Repeater { model: authorTitle.expanded ? catalog.authors : []
                        Nav { required property string modelData; text: modelData; category: "authors"; value: modelData } }
                }
            }
            Tool {
                symbol: "sun"
                text: ["System theme","Light theme","Dark theme"][prefs.theme]
                onClicked: prefs.theme = (prefs.theme + 1) % 3
            }
        }
        Rectangle { anchors.right: parent.right; height: parent.height; width: 1; color: palette.mid }
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: compact ? 0 : sidebar.width
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            spacing: 10
            Tool { symbol: "side"; hint: "Toggle sidebar"; onClicked: compact ? drawerOpen=!drawerOpen : prefs.sidebar=!prefs.sidebar }
            TextField {
                id: search
                objectName: "librarySearch"
                Layout.fillWidth: true
                Layout.maximumWidth: 410
                Layout.preferredHeight: 38
                leftPadding: 38; rightPadding: 36
                placeholderText: "Search books, tags, highlights"
                selectByMouse: true
                onTextEdited: updateView()
                onTextChanged: if (!text) updateView()
                background: Rectangle { radius: 8; color: palette.base; border.color: search.activeFocus ? palette.highlight : palette.mid }
                Glyph { name: "search"; ink: palette.placeholderText; x: 11; anchors.verticalCenter: parent.verticalCenter; implicitWidth: 17; implicitHeight: 17 }
                Tool { anchors.right: parent.right; visible: !!search.text; symbol: "close"; hint: "Clear"; onClicked: search.clear() }
            }
            Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
            Tool { visible: !quotes; symbol: "grid"; active: !prefs.listMode; hint: "Grid view"; onClicked: prefs.listMode=false }
            Tool { visible: !quotes; symbol: "list"; active: prefs.listMode; hint: "List view"; onClicked: prefs.listMode=true }
            Tool {
                text: catalog.importing ? "Importing…" : "Add books"
                symbol: "plus"; primary: true
                enabled: !catalog.importing
                onClicked: addMenu.popup(this,0,height+4)
                Menu {
                    id: addMenu
                    MenuItem { text: "Choose files…"; onTriggered: picker.open() }
                    MenuItem { text: "Import folder…"; onTriggered: folder.open() }
                    MenuItem { text: "Last import report"; enabled: !!catalog.importReport; onTriggered: reportDialog.open() }
                }
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: palette.mid }
        RowLayout {
            visible: !selection.length
            Layout.fillWidth: true; Layout.leftMargin: 32; Layout.rightMargin: 22
            Layout.preferredHeight: 88
            Label {
                text: group || section; textFormat: Text.PlainText
                font.family: "Liberation Serif"; font.pixelSize: 32; font.bold: true
                elide: Text.ElideRight; Layout.maximumWidth: shelfView.width * 0.45
            }
            Label { text: catalog.count; color: palette.placeholderText; Layout.leftMargin: 6; visible: catalog.count > 0 }
            Item { Layout.fillWidth: true }
            Tool {
                visible: !quotes && catalog.total
                text: sortNames[sorts.indexOf(order)] + (descending ? " ↓" : " ↑")
                symbol: "sort"; tint: palette.placeholderText
                onClicked: sortMenu.popup(this,0,height)
                Menu {
                    id: sortMenu
                    Repeater {
                        model: section === "All Books" ? sortNames : sortNames.slice(0,5)
                        MenuItem { required property string modelData; required property int index; text: modelData; onTriggered: sortBy(sorts[index]) }
                    }
                }
            }
        }
        RowLayout {
            visible: selection.length > 0
            Layout.fillWidth: true; Layout.margins: 16
            Tool { symbol: "close"; hint: "Clear selection"; onClicked: selection=[] }
            Label { text: selection.length+" selected"; Layout.fillWidth: true }
            Tool { text: "Edit"; symbol: "edit"; visible: selection.length === 1; onClicked: details(catalog.lookup(selection[0])) }
            Tool { text: "Organize"; symbol: "folder"; onClicked: organize.popup(this,0,height) }
            Tool { text: "Remove"; symbol: "trash"; onClicked: removeDialog.open() }
        }
        Row {
            visible: prefs.listMode && !quotes && catalog.count
            Layout.fillWidth: true; Layout.leftMargin: 73; Layout.rightMargin: 27
            Repeater {
                model: ["title","author","progress"]
                ItemDelegate {
                    required property string modelData
                    width: parent.width * (modelData==="title"?0.48:modelData==="author"?0.32:0.2)
                    height: 34
                    leftPadding: modelData==="title" ? 14 : 0
                    contentItem: Label {
                        color: palette.placeholderText
                        font.weight: Font.DemiBold
                        text: sortNames[sorts.indexOf(parent.modelData)] + (order===parent.modelData ? descending ? " ↓":" ↑":"")
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: sortBy(modelData)
                }
            }
        }
        Item {
            Layout.fillWidth: true; Layout.fillHeight: true
            ListView {
                id: grid
                objectName: "books"
                anchors.fill: parent; anchors.leftMargin: 18; anchors.rightMargin: 18
                readonly property int columns: rows ? 1 : Math.max(2,Math.floor(width/170))
                readonly property real cellWidth: width/columns
                readonly property real cellHeight: quotes ? 106 : rows ? 80 : Math.round(cellWidth*1.32)+82
                clip: true; boundsBehavior: Flickable.StopAtBounds
                function rebuild() { model=catalog.shelfRows(columns) }
                Component.onCompleted: rebuild()
                onColumnsChanged: rebuild()
                Connections { target: catalog; function onChanged() { grid.rebuild() } }
                keyNavigationEnabled: true
                ScrollBar.vertical: ScrollBar {}
                delegate: Column {
                    id: line
                    required property var modelData
                    required property int index
                    width: grid.width
                    RowLayout {
                        width: parent.width
                        visible: !!line.modelData.heading
                        height: 44
                        spacing: 12
                        Label { text: line.modelData.heading; textFormat: Text.PlainText
                            font.pixelSize: 18; font.weight: Font.DemiBold; elide: Text.ElideRight
                            Layout.leftMargin: 14; Layout.maximumWidth: grid.width-95 }
                        Label { text: line.modelData.count; color: palette.placeholderText; font.pixelSize: 13 }
                        Rectangle { Layout.fillWidth: true; Layout.rightMargin: 14; height: 1; color: palette.mid }
                    }
                    Row {
                        Repeater {
                            model: line.modelData.items
                            BookTile {
                                required property var modelData
                                book: modelData
                                focus: index===0
                                KeyNavigation.right: parent.children[index+1] || null
                                KeyNavigation.left: index>0 ? parent.children[index-1] : null
                            }
                        }
                    }
                }
            }
            component BookTile: ItemDelegate {
                id: tile
                Rectangle { visible: rows; height: 1; color: palette.mid; width: parent.width-16; x:8 }
                required property var book
                required property int index
                width: grid.cellWidth; height: grid.cellHeight
                readonly property bool picked: selection.includes(book.id)
                Accessible.name: book.title
                padding: 0
                onClicked: {
                    if(selection.length) toggle(book.id)
                    else read(book)
                }
                Keys.onReturnPressed: read(book)
                Keys.onSpacePressed: toggle(book.id)
                TapHandler { acceptedModifiers: Qt.ControlModifier; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: toggle(tile.book.id) }
                TapHandler { acceptedButtons: Qt.RightButton; onTapped: { if(!tile.picked) selection=[tile.book.id]; organize.popup(tile,point.position.x,point.position.y) } }
                background: Rectangle {
                    anchors.fill: parent; anchors.margins: 3
                    color: tile.picked ? palette.alternateBase : tile.hovered ? palette.base : "transparent"
                    radius: 7
                    border.color: tile.visualFocus || (grid.activeFocus && tile.activeFocus) ? palette.highlight : "transparent"
                }
                contentItem: Item {
                    Loader {
                        anchors.fill: parent; anchors.margins: rows ? 9 : 15
                        sourceComponent: quotes ? quoteItem : rows ? rowItem : gridItem
                    }
                    Tool {
                        visible: !quotes && (tile.hovered || tile.picked || selection.length || hovered)
                        anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 8
                        implicitWidth: 30; implicitHeight: 30
                        symbol: tile.picked ? "check" : "more"
                        hint: tile.picked ? "Deselect" : "Book actions"
                        primary: true
                        onClicked: { if(selection.length) toggle(tile.book.id); else { selection=[tile.book.id]; organize.popup(tile,tile.width-32,38) } }
                    }
                }
                Component {
                    id: gridItem
                    Column {
                        spacing: 5
                        Cover { width: parent.width; height: parent.height-54; book: tile.book }
                        Line { text: tile.book.title; font.pixelSize: 15; font.weight: Font.DemiBold; topPadding: 4 }
                        Line { text: tile.book.author || "Unknown author"; color: palette.placeholderText; font.pixelSize: 13 }
                    }
                }
                Component {
                    id: rowItem
                    Row {
                        Cover { width: 46; height: parent.height; book: tile.book }
                        Line { anchors.verticalCenter: parent.verticalCenter; width: (parent.width-46)*0.48; leftPadding: 14; text: tile.book.title; font.weight: Font.DemiBold }
                        Line { anchors.verticalCenter: parent.verticalCenter; width: (parent.width-46)*0.32; text: tile.book.author || "Unknown author" }
                        Line { anchors.verticalCenter: parent.verticalCenter; width: (parent.width-46)*0.2; text: tile.book.status === "Reading" ? Math.round(tile.book.progress*100)+"%" : tile.book.status; color: palette.placeholderText }
                    }
                }
                Component {
                    id: quoteItem
                    Column {
                        spacing: 9
                        Line { text: tile.book.quote; font.family: "Liberation Serif"; font.pixelSize: 19; maximumLineCount: 2; wrapMode: Text.Wrap }
                        Line { text: tile.book.title+"    ·    Page "+(tile.book.page+1); color: palette.placeholderText; leftPadding: 16
                            Rectangle { width: 8; height: 8; radius: 4; anchors.verticalCenter: parent.verticalCenter; color: tile.book.color } }
                    }
                }
            }
            ColumnLayout {
                anchors.centerIn: parent
                anchors.verticalCenterOffset: -44
                visible: !catalog.count
                spacing: 14
                Glyph { name: quotes ? "mark" : "open"; implicitWidth: 46; implicitHeight: 46; ink: palette.highlight; Layout.alignment: Qt.AlignHCenter }
                Label { text: catalog.importing ? "Importing books…" : search.text ? "No matches" : quotes ? "No highlights yet" : catalog.total ? "No books here yet" : "Add your first book"
                    font.family: "Liberation Serif"; font.pixelSize: 27; Layout.alignment: Qt.AlignHCenter }
                Label { text: search.text ? "Try a different title, author or tag." : quotes ? "Highlighted PDF passages appear here." : catalog.total ? "Organize books from All Books." : "Drop PDFs, EPUBs or a whole folder here."
                    color: palette.placeholderText; Layout.alignment: Qt.AlignHCenter }
                RowLayout {
                    visible: !catalog.total && !catalog.importing
                    Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 8
                    spacing: 12
                    Tool { text: "Choose files"; primary: true; symbol: "plus"; onClicked: picker.open() }
                    Tool { text: "Import folder"; symbol: "folder"; onClicked: folder.open() }
                }
            }
        }
    }
    DropArea {
        anchors.fill: parent
        enabled: !catalog.importing
        onDropped: drop => { if(drop.hasUrls) catalog.importFiles(drop.urls) }
        Rectangle { anchors.fill: parent; anchors.margins: 8; border.width: 3; border.color: palette.highlight; color: "transparent"; visible: parent.containsDrag }
    }
    Files.FileDialog { id: picker; title: "Add books"; fileMode: Files.FileDialog.OpenFiles; nameFilters: ["Books (*.pdf *.epub *.PDF *.EPUB)","All files (*)"]; onAccepted: catalog.importFiles(selectedFiles) }
    Files.FolderDialog { id: folder; title: "Import folder"; onAccepted: catalog.importFiles([selectedFolder]) }
    Files.FileDialog { id: coverPicker; title: "Choose cover"; nameFilters: ["Images (*.jpg *.jpeg *.png)"]; onAccepted: catalog.replaceCover(chosen.id, selectedFile) }
    Menu {
        id: manage
        property string collection
        MenuItem { text: "Rename"; onTriggered: editShelf(manage.collection) }
        MenuItem { text: "Delete collection"; onTriggered: deleteCollection.open() }
    }
    Menu {
        id: organize
        MenuItem { text: "Edit book…"; visible: selection.length===1; height: visible?implicitHeight:0; onTriggered: details(catalog.lookup(selection[0])) }
        MenuItem { text: "Set category…"; onTriggered: {
            bulkCategory.editText = selection.length === 1 ? catalog.lookup(selection[0]).category : ""
            categoryDialog.open()
            bulkCategory.forceActiveFocus()
        } }
        MenuItem { text: "Add tags…"; onTriggered: { moreTags.clear(); tagDialog.open() } }
        Menu {
            title: "Add to collection"
            MenuItem { text: "New collection…"; onTriggered: editShelf("") }
            Repeater { model: catalog.collections
                MenuItem { required property string modelData; text: modelData; onTriggered: change({addCollections:[modelData]}) } }
        }
        MenuItem { text: "Remove from collection"; enabled: section==="collections"; onTriggered: change({removeCollections:[group]}) }
        MenuItem { text: "Add to favorites"; onTriggered: change({favorite:1}) }
        MenuItem { text: "Remove from favorites"; onTriggered: change({favorite:0}) }
        MenuSeparator {}
        Repeater {
            model: ["Unread","Reading","Finished"]
            MenuItem { required property string modelData; text: "Mark as "+modelData.toLowerCase(); onTriggered: change({status:modelData}) }
        }
        MenuSeparator {}
        MenuItem { text: "Remove from library…"; onTriggered: removeDialog.open() }
    }
    component Sheet: Dialog {
        anchors.centerIn: parent
        modal: true; focus: true
        width: 410
        standardButtons: Dialog.Ok | Dialog.Cancel
        background: Rectangle { color: palette.window; border.color: palette.mid; radius: 10 }
    }
    Sheet {
        id: reportDialog
        title: "Last import report"
        standardButtons: Dialog.Close
        width: Math.min(560,shelfView.width-40)
        height: Math.min(520,shelfView.height-40)
        contentItem: ScrollView {
            TextArea {
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                textFormat: TextEdit.PlainText
                text: catalog.importReport
            }
        }
    }
    Sheet {
        id: collectionDialog
        property string previous
        title: previous ? "Rename collection" : "New collection"
        TextField { id: collectionName; width: parent.width; placeholderText: "Collection name"; onAccepted: collectionDialog.accept() }
        onAccepted: {
            const name = collectionName.text.trim()
            if(!name || name===previous) return
            if(catalog.collections.some(c=>c.toLowerCase()===name.toLowerCase() && c!==previous)) {root.notify("Collection already exists"); return}
            catalog.renameCollection(previous,name)
            if(!previous && selection.length) change({addCollections:[name]})
            if(previous && group===previous && section==="collections") navigate("collections",name)
        }
    }
    Sheet {
        id: deleteCollection
        title: "Delete collection?"
        Label { text: "Books will stay in the library." }
        onAccepted: { catalog.renameCollection(manage.collection,""); if(group===manage.collection) navigate("All Books") }
    }
    Sheet {
        id: removeDialog
        title: "Remove "+selection.length+" book(s)?"
        Label { width: parent.width; wrapMode: Text.Wrap; text: "Managed copies, highlights and bookmarks will be deleted. Your original files will be kept." }
        onAccepted: { catalog.remove(selection); selection=[] }
    }
    Sheet {
        id: tagDialog
        title: "Add tags"
        TextField { id: moreTags; width: parent.width; placeholderText: "Separate tags with commas"; onAccepted: tagDialog.accept() }
        onAccepted: change({addTags:moreTags.text.split(",")})
    }
    Sheet {
        id: categoryDialog
        title: "Set category"
        contentItem: ColumnLayout {
            ComboBox {
                id: bulkCategory
                Layout.fillWidth: true
                editable: true
                model: catalog.categories
                currentIndex: -1
                palette.highlightedText: root.palette.text
                onActivated: editText = currentText
            }
            Label { text: "Choose a category, type a new one or clear to unassign."; color: palette.placeholderText }
        }
        onAccepted: change({category:bulkCategory.editText.trim()})
    }
    Sheet {
        id: calibreDetails
        title: "Imported Calibre metadata"
        standardButtons: Dialog.Close
        width: Math.min(560,shelfView.width-40)
        height: Math.min(580,shelfView.height-40)
        contentItem: ScrollView {
            TextArea {
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                textFormat: TextEdit.PlainText
                text: Object.entries(chosen.calibre || {}).map(([key,value]) =>
                      key.charAt(0).toUpperCase()+key.slice(1).replace(/_/g," ")+"\n"+
                      (Array.isArray(value) ? value.join(", ") : value)).join("\n\n")
            }
        }
    }
    Sheet {
        id: editor
        title: "Edit book"
        contentItem: GridLayout {
            columns: 2
            Label { text: "Title" }
            TextField { id: titleField; Layout.fillWidth: true }
            Label { text: "Author" }
            TextField { id: authorField; Layout.fillWidth: true }
            Label { text: "Publisher" }
            TextField { id: publisher; Layout.fillWidth: true }
            Label { text: "Year" }
            TextField { id: year; Layout.fillWidth: true }
            Label { text: "Category" }
            TextField { id: categoryField; Layout.fillWidth: true; placeholderText: "Uncategorized" }
            Label { text: "Tags" }
            TextField { id: tags; Layout.fillWidth: true; placeholderText: "Comma-separated tags" }
            Label { text: "Collections" }
            Label { Layout.fillWidth: true; elide: Text.ElideRight; text: chosen.collections ? chosen.collections.join(", ") || "None" : ""; textFormat: Text.PlainText }
            RowLayout {
                Layout.columnSpan: 2
                Tool { text: "Replace cover…"; onClicked: coverPicker.open() }
                Tool { text: "Calibre details"; visible: !!chosen.calibre; onClicked: calibreDetails.open() }
            }
        }
        onAccepted: {
            catalog.edit([chosen.id],{title:titleField.text.trim() || chosen.title,author:authorField.text.trim(),
                         category:categoryField.text.trim(),publisher:publisher.text.trim(),year:year.text.trim(),tags:tags.text.split(",")})
            selection=[]
        }
    }
}

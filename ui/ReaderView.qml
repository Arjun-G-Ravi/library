import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

FocusScope {
    id: view
    component Choice: ComboBox {
        palette.highlightedText: root.palette.text
    }
    focus: true
    signal leave()
    property var book: ({})
    property bool epub: book.format === "epub"
    property var info: ({sizes:[],outline:[]})
    property var pages: []
    property int page: 0
    property real zoom: 1
    property string fit: "Width"
    property string panel: ""
    property bool full: root.visibility === Window.FullScreen
    property bool wasMaximized: false
    property bool finding: false
    property var hits: []
    property int hit: -1
    property var selected: ({})
    property bool ready: false
    readonly property var chapters: info.outline.filter(item => item.page >= 0 && item.page < pages.length)
    readonly property var chapterPages: [...new Set(chapters.map(item => item.page))].sort((a,b) => a-b)
    function chapterAt(index) {
        let current = -1
        while(current+1 < chapterPages.length && chapterPages[current+1] <= index) ++current
        return current
    }
    function chapterTitle(index) {
        const start = chapterPages[chapterAt(index)]
        return chapters.find(item => item.page === start)?.title || ""
    }
    function stepChapter(delta) {
        const target = chapterPages[chapterAt(page)+delta]
        if(target !== undefined) jump(target)
    }
    function contents() {
        panel="Contents"
        chapterQuery.forceActiveFocus()
        chapterQuery.selectAll()
    }
    readonly property var colors: ["#ffcc40","#68d098","#66abf4","#f283ae"]
    readonly property bool pinned: reader.bookmarks.some(p=>p.page===page)
    Settings {
        id: type
        location: StandardPaths.writableLocation(StandardPaths.AppConfigLocation) + "/settings.ini"
        category: "epub"
        property int pixels: 19
        property int margin: 40
        property double spacing: 1.5
        property int theme: 0
        property bool sans: false
    }

    function openBook(item) {
        book = item
        forceActiveFocus()
        if (!load()) return false
        if (item.markId) {
            const mark = reader.highlights.find(m => m.id === item.markId)
            if (mark) reveal(mark.segments[0])
        }
        return true
    }
    function load() {
        const style = epub ? {width: Math.max(290,Math.min(820,Math.floor(scroll.width-44))),
                             height: Math.max(300,Math.floor(scroll.height-32)),
                             fontSize:type.pixels,margin:type.margin,spacing:type.spacing,
                             sans:type.sans,theme:type.theme} : {}
        const data = reader.open(book.id,style)
        if(!data.url) return false
        info=data
        layoutPages(data.page,data.offset)
        ready=true
        if(finding && query.text) reader.find(query.text)
        return true
    }
    function position() {
        const p=pages[page]
        return p ? Math.max(0,(scroll.contentY+16-p.y)/p.height) : 0
    }
    function save() { if(ready) reader.save(page,position()) }
    function layoutPages(target,offset) {
        const items=[]
        let y=16, maxWidth=scroll.width
        for(const s of info.sizes) {
            const scale = epub ? 1 : fit==="Width" ? (scroll.width-48)/s.width :
                          fit==="Page" ? Math.min((scroll.width-48)/s.width,(scroll.height-32)/s.height) : zoom
            const w=s.width*scale,h=s.height*scale
            items.push({y:y,width:w,height:h,scale:scale})
            maxWidth=Math.max(maxWidth,w+32)
            y+=h+16
        }
        for(const p of items) p.x=Math.floor((maxWidth-p.width)/2)
        pages=items
        scroll.contentHeight=Math.max(scroll.height,y)
        scroll.contentWidth=maxWidth
        scroll.contentX=(maxWidth-scroll.width)/2
        jump(target,offset)
    }
    function jump(index,offset=0) {
        if(!pages.length)return
        index=Math.max(0,Math.min(index,pages.length-1))
        const dest=pages[index]
        scroll.contentY=Math.max(0,Math.min(dest.y-16+offset*dest.height,scroll.contentHeight-scroll.height))
        page=index
        saveLater.restart()
    }
    function reveal(segment) {
        const p=pages[segment.page]
        const line=segment.lines[0]
        jump(segment.page,Math.max(0,(line[1]*p.scale-scroll.height*0.28)/p.height))
        scroll.contentX=Math.min(scroll.contentWidth-scroll.width,Math.max(0,p.x+line[0]*p.scale-60))
    }
    function atY(y) {
        let a=0,b=pages.length
        while(a+1<b){
            let middle=Math.floor((a+b)/2)
            if(pages[middle].y<=y) a=middle
            else b=middle
        }
        return a
    }
    function setZoom(value,mode="Manual") {
        if(epub){
            type.pixels=Math.max(12,Math.min(38,value))
            resize.restart()
        }else{
            fit=mode
            zoom=Math.max(0.35,Math.min(4,value))
            layoutPages(page,position())
        }
    }
    function adjust(delta) {
        if(!ready) return
        setZoom(epub?type.pixels+delta:pages[page].scale+delta*0.15)
    }
    function toggleFull() {
        if(full) {
            if(wasMaximized)root.showMaximized()
            else root.showNormal()
        } else {
            wasMaximized=root.visibility===Window.Maximized
            panel=""
            finding=false
            root.showFullScreen()
        }
    }
    function back() {
        save()
        ready=false
        if(full) toggleFull()
        reader.close()
        leave()
    }
    function startFind() {
        finding=true
        query.forceActiveFocus()
        query.selectAll()
    }
    function stepHit(delta) {
        if(!hits.length)return
        hit=(hit+delta+hits.length)%hits.length
        reveal(hits[hit])
    }
    function paintMark(color) {
        if(selected.id) reader.changeHighlight(selected.id,color)
        else reader.highlight(selected,color)
        tools.close()
        selected={}
    }
    function popupAt(x,y) {
        tools.x=Math.max(6,Math.min(x-tools.width/2,width-tools.width-6))
        tools.y=Math.min(height-tools.height-8,y>90?y-tools.height-30:y+24)
        tools.open()
    }
    onFindingChanged: if(!finding) { reader.find(""); query.clear(); forceActiveFocus() }
    Connections {
        target: root
        function onClosing(close) { view.save() }
    }
    Connections {
        target: reader
        function onResults(found) {
            hits=found
            hit=-1
            if(hits.length)stepHit(1)
        }
    }
    Timer { id: saveLater; interval: 500; onTriggered: save() }
    Timer {
        id: resize
        interval: 140
        onTriggered: {
            if(!ready)return
            if(epub){save();load()}
            else layoutPages(page,position())
        }
    }
    Shortcut { sequence: "Ctrl+L"; onActivated: back() }
    Shortcut { sequence: "Ctrl+F"; onActivated: startFind() }
    Shortcut { sequence: "Ctrl+T"; onActivated: contents() }
    Shortcut { sequence: "Ctrl+G"; onActivated: { if(full)toggleFull(); pageInput.forceActiveFocus(); pageInput.selectAll() } }
    Shortcut { sequence: "Ctrl+Down"; onActivated: stepChapter(1) }
    Shortcut { sequence: "Ctrl+Up"; onActivated: stepChapter(-1) }
    Shortcut { sequence: "Ctrl+B"; onActivated: reader.bookmark(page) }
    Shortcut { sequence: "Ctrl+H"; enabled: !epub && !!selected.quote; onActivated: paintMark(colors[0]) }
    Shortcut { sequence: "Ctrl+C"; enabled: !!selected.quote; onActivated: reader.copy(selected.quote) }
    Shortcut { sequences: ["Ctrl++","Ctrl+="]; onActivated: adjust(1) }
    Shortcut { sequence: "Ctrl+-"; onActivated: adjust(-1) }
    Shortcut { sequence: "Ctrl+0"; onActivated: setZoom(epub?19:1,"Width") }
    Shortcut { sequence: "F11"; onActivated: toggleFull() }
    Shortcut { sequence: "Escape"; onActivated: {
        if(tools.opened)tools.close()
        else if(finding)finding=false
        else if(panel)panel=""
        else if(full)toggleFull()
        else back()
    }}
    Keys.onPressed: event => {
        switch(event.key){
        case Qt.Key_Right: case Qt.Key_PageDown: case Qt.Key_Space: jump(page+1); break
        case Qt.Key_Left: case Qt.Key_PageUp: jump(page-1); break
        case Qt.Key_Down: scroll.contentY=Math.min(scroll.contentHeight-scroll.height,scroll.contentY+60);break
        case Qt.Key_Up: scroll.contentY=Math.max(0,scroll.contentY-60);break
        case Qt.Key_Home: jump(0);break
        case Qt.Key_End: jump(pages.length-1);break
        default:return
        }
        event.accepted=true
    }
    ColumnLayout {
        anchors.fill: parent; spacing: 0
        RowLayout {
            visible: !full
            Layout.fillWidth: true
            Layout.margins: 10
            spacing: 6
            Tool { symbol:"back"; text:view.width>840?"Library":""; hint:"Back to library (Ctrl+L)"; onClicked: back() }
            Tool { symbol:"side"; active: !!panel; hint:"Contents and bookmarks"; onClicked: panel=panel?"":"Contents" }
            Label { Layout.fillWidth:true; leftPadding:12; rightPadding:8; text:book.title || ""; textFormat:Text.PlainText
                    horizontalAlignment:Text.AlignHCenter; font.weight:Font.DemiBold; elide:Text.ElideRight }
            Tool { symbol:"search"; hint:"Find in book"; active:finding; onClicked: finding ? finding=false : startFind() }
            Tool { symbol:"minus"; hint:"Zoom out"; onClicked: adjust(-1) }
            Tool { text:epub?"Aa":(pages[page]?Math.round(pages[page].scale*100)+"%":"Fit"); hint:epub?"Reading preferences":"Page fit"
                onClicked: epub ? typography.open() : fits.popup(this,0,height)
                Menu {
                    id: fits
                    MenuItem {text:"Fit width"; onTriggered:setZoom(1,"Width")}
                    MenuItem {text:"Fit page"; onTriggered:setZoom(1,"Page")}
                    MenuItem {text:"100%"; onTriggered:setZoom(1)}
                }
            }
            Tool { symbol:"plus"; hint:"Zoom in"; onClicked:adjust(1) }
            Tool { symbol:"bookmark"; hint:pinned?"Remove bookmark":"Bookmark page"; active:pinned; onClicked:reader.bookmark(page) }
            Tool { symbol:"full"; hint:"Fullscreen (F11)"; onClicked:toggleFull() }
        }
        RowLayout {
            visible:finding; Layout.fillWidth:true; Layout.margins:8
            TextField { id:query; Layout.fillWidth:true; placeholderText:"Find in book"; selectByMouse:true
                onTextEdited:findDelay.restart()
                onAccepted:if(findDelay.running){findDelay.stop();reader.find(text)}else stepHit(1)
                Timer {id:findDelay;interval:320;onTriggered:reader.find(query.text)}
            }
            Label {text:(hit+1)+" / "+hits.length}
            Tool {symbol:"prev";hint:"Previous match";onClicked:stepHit(-1)}
            Tool {symbol:"next";hint:"Next match";onClicked:stepHit(1)}
            Tool {symbol:"close";hint:"Close search";onClicked:finding=false}
        }
        Rectangle {Layout.fillWidth:true;height:1;color:palette.mid}
        RowLayout {
            Layout.fillWidth:true; Layout.fillHeight:true; spacing:0
            ColumnLayout {
                visible:!!panel
                Layout.preferredWidth:245;Layout.maximumWidth:245;Layout.fillHeight:true
                Choice {
                    Layout.fillWidth:true; Layout.margins:10
                    model:epub?["Contents","Bookmarks"]:["Contents","Thumbnails","Bookmarks","Highlights"]
                    currentIndex:Math.max(0,model.indexOf(panel))
                    onActivated:panel=currentText
                }
                TextField {
                    id: chapterQuery
                    visible: panel==="Contents" && chapters.length>0
                    Layout.fillWidth:true; Layout.leftMargin:10; Layout.rightMargin:10
                    placeholderText:"Filter chapters"
                    onAccepted: if(entries.count) { jump(entries.model[0].page); view.forceActiveFocus() }
                }
                ListView {
                    id:entries
                    Layout.fillWidth:true;Layout.fillHeight:true;clip:true;spacing:3
                    model:panel==="Contents"?chapters.filter(c=>c.title.toLowerCase().includes(chapterQuery.text.trim().toLowerCase())):panel==="Highlights"?reader.highlights:panel==="Bookmarks"?reader.bookmarks:panel==="Thumbnails"?pages.length:0
                    ScrollBar.vertical:ScrollBar {}
                    Label {visible:parent.count===0;anchors.centerIn:parent;text:panel==="Contents" ? (chapters.length?"No matching chapters":"No chapter outline") : "No "+panel.toLowerCase();color:palette.placeholderText}
                    delegate:ItemDelegate {
                        id:entry
                        required property int index
                        required property var modelData
                        readonly property int targetPage:typeof modelData==="number"?index:modelData.page
                        width:ListView.view.width
                        height:panel==="Thumbnails"?202:panel==="Highlights"?100:panel==="Contents"?76:52
                        highlighted:targetPage===(panel==="Contents"?chapterPages[chapterAt(view.page)]:view.page)
                        contentItem:Column {
                            spacing:5
                            Image {visible:panel==="Thumbnails";width:parent.width;height:158;sourceSize.width:144
                                asynchronous:true;fillMode:Image.PreserveAspectFit;source:visible?info.url+entry.index:""}
                            Label {width:parent.width;textFormat:Text.PlainText
                                text:entry.modelData.title || entry.modelData.quote || "Page "+(entry.targetPage+1)
                                wrapMode:Text.Wrap;maximumLineCount:panel==="Highlights"?3:2;elide:Text.ElideRight
                                leftPadding:(entry.modelData.depth||0)*10
                                horizontalAlignment:panel==="Thumbnails"?Text.AlignHCenter:Text.AlignLeft}
                            Label {visible:panel==="Highlights" || panel==="Contents";text:"Page "+(entry.targetPage+1);color:palette.placeholderText;font.pixelSize:12}
                        }
                        onClicked:{
                            if(panel==="Highlights"){
                                reveal(modelData.segments[0])
                                selected=modelData
                                popupAt(view.width/2,130)
                            } else jump(targetPage)
                        }
                    }
                }
            }
            Flickable {
                id:scroll
                objectName:"readerScroll"
                Layout.fillWidth:true; Layout.fillHeight:true
                clip:true;boundsBehavior:Flickable.StopAtBounds
                onWidthChanged:resize.restart()
                onHeightChanged:resize.restart()
                onContentYChanged: {
                    if(ready && pages.length){
                        page=atY(contentY+18)
                        saveLater.restart()
                    }
                }
                ScrollBar.vertical: ScrollBar {}
                ScrollBar.horizontal: ScrollBar {}
                Rectangle {parent:scroll;anchors.fill:parent;z:-1;color:epub?["white","#f3e7cb","#222724"][type.theme]:palette.base}
                Repeater {
                    // Reuse a ring of page items so scrolling keeps visible textures alive.
                    model: Math.min(pages.length,Math.max(6,atY(scroll.contentY+scroll.height)-atY(scroll.contentY)+5))
                    Item {
                        id:sheet
                        required property int index
                        readonly property int start: Math.max(0,atY(scroll.contentY)-2)
                        readonly property int number: start+(index-start%pool.count+pool.count)%pool.count
                        readonly property var rect: pages[number]
                        visible: !!rect
                        x:rect?rect.x:0;y:rect?rect.y:0
                        width:rect?rect.width:0;height:rect?rect.height:0
                        Rectangle {anchors.fill:parent;color:epub?["white","#f3e7cb","#222724"][type.theme]:"white"}
                        Image {
                            id:picture
                            anchors.fill:parent
                            source:sheet.rect?info.url+sheet.number:""
                            sourceSize.width:Math.max(1,Math.round(width*Screen.devicePixelRatio))
                            asynchronous:true;cache:false
                        }
                        Label {anchors.centerIn:parent;visible:picture.status===Image.Error;text:"Could not render page";color:"#333"}
                        Canvas {
                            id:overlay
                            anchors.fill:parent
                            property var saved: reader.highlights
                            property var selection: selected
                            property var result: hits[hit]
                            property int number:sheet.number
                            onSavedChanged:requestPaint()
                            onSelectionChanged:requestPaint()
                            onResultChanged:requestPaint()
                            onNumberChanged:requestPaint()
                            onPaint:{
                                const c=getContext("2d")
                                c.reset()
                                if(!sheet.rect)return
                                const k=sheet.rect.scale
                                function draw(part,color,alpha){
                                    if(part.page!==number)return
                                    c.fillStyle=color
                                    c.globalAlpha=alpha
                                    for(const q of part.lines){
                                        c.beginPath()
                                        c.moveTo(q[0]*k,q[1]*k)
                                        for(let i=2;i<8;i+=2)c.lineTo(q[i]*k,q[i+1]*k)
                                        c.closePath();c.fill()
                                    }
                                }
                                for(const mark of saved)
                                    for(const part of mark.segments)draw(part,mark.color,0.46)
                                if(selection.segments && !selection.id)
                                    for(const part of selection.segments)draw(part,"#67a7ec",0.42)
                                if(result)draw(result,"#ff9524",0.6)
                            }
                        }
                    }
                    id:pool
                }
                MouseArea {
                    id:mouse
                    anchors.fill:parent
                    cursorShape:Qt.IBeamCursor
                    preventStealing:true
                    property point origin
                    property int first
                    property bool dragging:false
                    Timer {
                        interval: 24; repeat: true; running: mouse.dragging && mouse.pressed
                        onTriggered: {
                            const y=mouse.mouseY-scroll.contentY
                            const step=y<28?-12:y>scroll.height-28?12:0
                            if(!step)return
                            scroll.contentY=Math.max(0,Math.min(scroll.contentHeight-scroll.height,scroll.contentY+step))
                            const last=atY(mouse.mouseY)
                            selected=reader.select(mouse.first,mouse.origin,last,mouse.pointOn(last,mouse.mouseX,mouse.mouseY))
                        }
                    }
                    function pointOn(i,x,y){
                        const r=pages[i]
                        return Qt.point((x-r.x)/r.scale,(y-r.y)/r.scale)
                    }
                    onPressed:e=>{
                        if(!ready)return
                        view.forceActiveFocus()
                        tools.close()
                        selected={}
                        first=atY(e.y)
                        origin=pointOn(first,e.x,e.y)
                        dragging=false
                    }
                    onPositionChanged:e=>{
                        if(!pressed || !ready)return
                        const last=atY(e.y)
                        const end=pointOn(last,e.x,e.y)
                        if(last!==first || Math.abs(end.x-origin.x)>2 || Math.abs(end.y-origin.y)>2){
                            dragging=true
                            selected=reader.select(first,origin,last,end)
                        }
                    }
                    onReleased:e=>{
                        if(!ready)return
                        if(!dragging){
                            for(const mark of reader.highlights)for(const part of mark.segments){
                                if(part.page!==first)continue
                                for(const q of part.lines){
                                    if(origin.x>=Math.min(q[0],q[6]) && origin.x<=Math.max(q[2],q[4]) &&
                                       origin.y>=Math.min(q[1],q[3]) && origin.y<=Math.max(q[5],q[7]))selected=mark
                                }
                            }
                        }
                        if(selected.quote){
                            const v=mapToItem(view,e.x,e.y)
                            popupAt(v.x,v.y)
                        }else if(dragging)root.notify("No selectable text here")
                    }
                    onWheel:e=>{
                        if(e.modifiers & Qt.ControlModifier)adjust(e.angleDelta.y>0?1:-1)
                        else if(!epub && !(e.modifiers & Qt.ShiftModifier) && (e.pixelDelta.y || e.angleDelta.y)) {
                            const dy=e.pixelDelta.y || e.angleDelta.y/120*24*Qt.styleHints.wheelScrollLines
                            scroll.cancelFlick()
                            scroll.contentY=Math.max(0,Math.min(scroll.contentHeight-scroll.height,scroll.contentY-2*dy))
                            e.accepted=true
                        }
                        else e.accepted=false
                    }
                }
            }
        }
        RowLayout {
            visible:!full; Layout.fillWidth:true; Layout.preferredHeight:46
            Layout.leftMargin:12; Layout.rightMargin:12
            Tool {visible:!!chapters.length;symbol:"prev";hint:"Previous chapter (Ctrl+Up)";enabled:chapterAt(page)>0;onClicked:stepChapter(-1)}
            ItemDelegate {
                visible:!!chapters.length
                Layout.preferredWidth:Math.min(240,view.width*0.24)
                contentItem:Label {text:chapterTitle(page) || "Chapters";textFormat:Text.PlainText;elide:Text.ElideRight;color:palette.highlight}
                onClicked:contents()
                ToolTip.visible:hovered
                ToolTip.text:"Find a chapter (Ctrl+T)"
            }
            Tool {visible:!!chapters.length;symbol:"next";hint:"Next chapter (Ctrl+Down)";enabled:chapterAt(page)+1<chapterPages.length;onClicked:stepChapter(1)}
            Slider {
                id:scrub
                Layout.fillWidth:true
                from:0; to:Math.max(1,pages.length-1); stepSize:1
                enabled:pages.length>1
                Accessible.name:"Jump to page"
                Binding on value {value:view.page;when:!scrub.pressed}
                onMoved:jump(Math.round(value))
                ToolTip.visible:pressed
                ToolTip.text:"Page "+(Math.round(value)+1)+"  "+chapterTitle(Math.round(value))
            }
            Tool {symbol:"prev";hint:"Previous page";enabled:page>0;onClicked:jump(page-1)}
            TextField {id:pageInput;Layout.preferredWidth:64;horizontalAlignment:Text.AlignHCenter;selectByMouse:true
                validator:IntValidator {bottom:1;top:pages.length}
                Binding on text {value:String(page+1);when:!pageInput.activeFocus}
                onAccepted:{jump(Number(text)-1);view.forceActiveFocus()}}
            Label {text:"/  "+pages.length; color:palette.placeholderText}
            Tool {symbol:"next";hint:"Next page";enabled:page<pages.length-1;onClicked:jump(page+1)}
        }
    }
    Popup {
        id:tools
        padding:6
        closePolicy:Popup.CloseOnPressOutside
        onClosed:selected={}
        background:Rectangle {radius:9;color:palette.window;border.color:palette.mid}
        contentItem:RowLayout {
            Tool {symbol:"copy";hint:"Copy";onClicked:{reader.copy(selected.quote);tools.close()}}
            Repeater {
                model:epub?[]:colors
                Tool {
                    required property int index
                    required property string modelData
                    hint:["Yellow","Green","Blue","Pink"][index]+" highlight"
                    Rectangle {anchors.centerIn:parent;width:21;height:21;radius:11;color:parent.modelData
                        border.width:selected.color===color.toString()?2:0;border.color:palette.text}
                    onClicked:paintMark(modelData)
                }
            }
            Tool {visible:!!selected.id;symbol:"trash";hint:"Delete highlight";onClicked:paintMark("")}
        }
    }
    Popup {
        id:typography
        x:parent.width-width-14;y:54
        contentItem:ColumnLayout {
            Label {text:"Reading preferences";font.bold:true}
            Choice {model:["Serif","Sans serif"];currentIndex:type.sans?1:0;onActivated:{type.sans=currentIndex===1;resize.restart()}}
            Choice {model:["Paper","Sepia","Night"];currentIndex:type.theme;onActivated:{type.theme=currentIndex;resize.restart()}}
            Label {text:"Text size    "+type.pixels}
            Slider {from:12;to:38;stepSize:1;value:type.pixels;onMoved:setZoom(value)}
            Label {text:"Line spacing    "+type.spacing.toFixed(1)}
            Slider {from:1.1;to:2;stepSize:0.1;value:type.spacing;onMoved:{type.spacing=value;resize.restart()}}
            Label {text:"Margins    "+type.margin}
            Slider {from:12;to:80;stepSize:4;value:type.margin;onMoved:{type.margin=value;resize.restart()}}
        }
    }
}

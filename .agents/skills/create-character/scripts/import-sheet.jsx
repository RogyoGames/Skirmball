(function(){
    function encode(v){if(v===null||v===undefined)return'null';if(typeof v==='string')return'"'+v.replace(/\\/g,'\\\\').replace(/"/g,'\\"').replace(/\r/g,'\\r').replace(/\n/g,'\\n')+'"';if(typeof v==='number'||typeof v==='boolean')return String(v);var a=[],k;if(v instanceof Array){for(k=0;k<v.length;k++)a.push(encode(v[k]));return'['+a.join(',')+']';}for(k in v)if(v.hasOwnProperty(k))a.push(encode(k)+':'+encode(v[k]));return'{'+a.join(',')+'}';}
    var interaction=app.userInteractionLevel,coordinates=app.coordinateSystem;
    try{
        app.userInteractionLevel=UserInteractionLevel.DONTDISPLAYALERTS;app.coordinateSystem=CoordinateSystem.DOCUMENTCOORDINATESYSTEM;
        var output=new File(sheet.output);if(output.exists)throw new Error('Native output already exists');
        var doc=app.open(new File(sheet.svg));doc.activate();
        var rect=doc.artboards[0].artboardRect;
        if(Math.abs(rect[2]-rect[0]-sheet.width)>.01||Math.abs(rect[1]-rect[3]-sheet.height)>.01)throw new Error('SVG import changed authoring scale');
        var groups={},length=doc.groupItems.length;
        for(var i=0;i<length;i++)groups[doc.groupItems[i].name]=doc.groupItems[i];
        var items=doc.pageItems,total=items.length;
        for(var i=0;i<total;i++){var item=items[i];if(sheet.names[item.name])item.name=sheet.names[item.name];}
        var rows={},metadata=[];
        for(var i=0;i<sheet.frames.length;i++){
            var frame=sheet.frames[i],group=groups[frame.importId];if(!group)throw new Error('Missing imported frame '+frame.importId);
            if(!rows[frame.row]){var layer=doc.layers.add();layer.name=frame.rowLabel;rows[frame.row]=layer;}
            group.move(rows[frame.row],ElementPlacement.PLACEATEND);group.name=frame.id;group.note=encode(frame.note);
            var boardRect=[rect[0]+frame.x,rect[1]-frame.y,rect[0]+frame.x+frame.width,rect[1]-frame.y-frame.height];
            var board=i===0?doc.artboards[0]:doc.artboards.add(boardRect);board.artboardRect=boardRect;board.name=frame.id;
            metadata.push({id:frame.id,width:frame.width,height:frame.height,note:group.note});
        }
        var labels=doc.layers.add();labels.name='Animation labels';labels.printable=false;
        var labelled={};
        for(var i=0;i<sheet.frames.length;i++){
            var frame=sheet.frames[i];
            if(!labelled[frame.row]){var title=labels.textFrames.add();title.contents=frame.rowLabel;title.position=[rect[0],rect[1]-frame.y+35];title.textRange.characterAttributes.size=17;labelled[frame.row]=true;}
            var label=labels.textFrames.add();label.contents=frame.id;label.position=[rect[0]+frame.x+4,rect[1]-frame.y+14];label.textRange.characterAttributes.size=8;
        }
        labels.locked=true;
        if(doc.rasterItems.length||doc.placedItems.length||doc.symbolItems.length)throw new Error('Unexpected non-native artwork');
        var options=new IllustratorSaveOptions();options.pdfCompatible=true;options.compressed=true;options.compatibility=Compatibility.ILLUSTRATOR17;
        doc.selection=null;doc.artboards.setActiveArtboardIndex(0);doc.saveAs(output,options);
        doc.close(SaveOptions.DONOTSAVECHANGES);doc=app.open(output);doc.activate();
        if(!doc.saved||doc.artboards.length!==sheet.frames.length)throw new Error('Saved native sheet failed reopening');
        app.executeMenuCommand('fitall');
        return encode({ok:true,output:output.fsName,artboards:doc.artboards.length,paths:doc.pathItems.length,rasters:doc.rasterItems.length,placed:doc.placedItems.length,symbols:doc.symbolItems.length});
    }catch(error){return encode({ok:false,error:String(error),line:error.line});}
    finally{app.userInteractionLevel=interaction;app.coordinateSystem=coordinates;}
}());

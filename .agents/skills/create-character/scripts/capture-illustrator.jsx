(function () {
    function encode(v) { if(v===null||v===undefined)return 'null';if(typeof v==='string')return '"'+v.replace(/\\/g,'\\\\').replace(/"/g,'\\"').replace(/\r/g,'\\r').replace(/\n/g,'\\n').replace(/\t/g,'\\t')+'"';if(typeof v==='number'||typeof v==='boolean')return String(v);var a=[],k;if(v instanceof Array){for(k=0;k<v.length;k++)a.push(encode(v[k]));return '['+a.join(',')+']';}for(k in v)if(v.hasOwnProperty(k))a.push(encode(k)+':'+encode(v[k]));return '{'+a.join(',')+'}'; }
    var coordinates=app.coordinateSystem,interaction=app.userInteractionLevel;
    try {
        app.coordinateSystem=CoordinateSystem.DOCUMENTCOORDINATESYSTEM;
        app.userInteractionLevel=UserInteractionLevel.DONTDISPLAYALERTS;
        var source=new File(request.source),doc=null;
        for(var i=0;i<app.documents.length;i++){try{if(app.documents[i].fullName.fsName===source.fsName)doc=app.documents[i];}catch(ignore){}}
        if(!doc)doc=app.open(source);
        if(!doc.saved)throw new Error('Save and preserve manual Illustrator changes before export');
        doc.activate();
        if(doc.rasterItems.length||doc.placedItems.length||doc.symbolItems.length)throw new Error('Character export requires native expanded vector paths');
        function point(p,r){return [p[0]-r[0],r[1]-p[1]];}
        function rgb(c){if(c.typename!=='RGBColor')throw new Error('RGB artwork required');return [c.red,c.green,c.blue];}
        function verify(item){
            if(item.hidden || item.guides)throw new Error('Hidden art or guide inside frame group');
            if(item.typename==='GroupItem'){
                if(item.clipped)throw new Error('Expand clipped artwork before export');
                for(var k=0;k<item.pageItems.length;k++)if(item.pageItems[k].parent===item)verify(item.pageItems[k]);
            }else{
                if(item.typename!=='PathItem')throw new Error('Unsupported native artwork: '+item.typename);
                if(item.filled)rgb(item.fillColor);if(item.stroked)rgb(item.strokeColor);
            }
        }
        function capture(item,r){
            if(item.hidden || item.guides)throw new Error('Hidden art or guide inside frame group');
            var result={name:item.name,type:item.typename,opacity:item.opacity/100};
            if(item.typename==='GroupItem'){
                if(item.clipped)throw new Error('Expand clipped artwork before export');
                result.children=[];
                for(var k=item.pageItems.length-1;k>=0;k--)if(item.pageItems[k].parent===item)result.children.push(capture(item.pageItems[k],r));
                return result;
            }
            if(item.typename!=='PathItem')throw new Error('Unsupported native artwork: '+item.typename);
            result.fill=item.filled?rgb(item.fillColor):null;result.stroke=item.stroked?rgb(item.strokeColor):null;
            result.width=item.strokeWidth;result.closed=item.closed;result.join=String(item.strokeJoin);result.cap=String(item.strokeCap);result.miter=item.strokeMiterLimit;
            result.points=[];for(var k=0;k<item.pathPoints.length;k++){var p=item.pathPoints[k];result.points.push({a:point(p.anchor,r),l:point(p.leftDirection,r),r:point(p.rightDirection,r)});}
            return result;
        }
        var boards=[],groups={},count=doc.groupItems.length;
        for(var g=0;g<count;g++)groups[doc.groupItems[g].name]=doc.groupItems[g];
        for(var i=0;i<doc.artboards.length;i++){
            var board=doc.artboards[i],group=groups[board.name],rect=board.artboardRect;
            if(!group)throw new Error('Missing frame group '+board.name);
            var record={id:board.name,width:rect[2]-rect[0],height:rect[1]-rect[3],note:group.note};
            if(request.geometry!==false)record.drawing=capture(group,rect);else verify(group);
            boards.push(record);
        }
        var file=new File(request.output);file.encoding='UTF-8';if(!file.open('w'))throw new Error('Cannot write native readback');file.write(encode({boards:boards}));file.close();
        return encode({ok:true,boards:boards.length,saved:doc.saved});
    }catch(error){return encode({ok:false,error:String(error),line:error.line});}
    finally{app.coordinateSystem=coordinates;app.userInteractionLevel=interaction;}
}());

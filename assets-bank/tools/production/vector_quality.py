"""Measure visible raster changes on light/dark backgrounds and silhouette coverage."""
from PIL import Image, ImageChops, ImageStat


def compare(original, optimized):
    if original.size != optimized.size:
        raise ValueError('Optimized frame dimensions changed')
    differences=[]
    for color in ('black','white'):
        background=Image.new('RGBA',original.size,color)
        before=Image.alpha_composite(background,original).convert('RGB')
        after=Image.alpha_composite(background,optimized).convert('RGB')
        differences.append(ImageChops.difference(before,after))
    difference=ImageChops.lighter(*differences)
    channels=difference.split()
    largest=ImageChops.lighter(ImageChops.lighter(channels[0],channels[1]),channels[2])
    changed=sum(largest.histogram()[17:])
    a=original.getchannel('A').point(lambda value:255 if value>127 else 0)
    b=optimized.getchannel('A').point(lambda value:255 if value>127 else 0)
    silhouette=ImageChops.difference(a,b).histogram()[255]
    foreground=ImageChops.lighter(a,b).histogram()[255]
    mean=sum(ImageStat.Stat(difference).mean)/3
    report={'meanChannelError':mean,'pixelsAbove16':changed,'silhouettePixels':silhouette,
            'silhouetteFraction':silhouette/max(1,foreground)}
    # These are raster acceptance limits, not a claim of artistic approval.
    if mean>.04 or changed>max(4,original.width*original.height*.001) or report['silhouetteFraction']>.002:
        raise ValueError('Visual optimization exceeded raster limits: '+str(report))
    return report

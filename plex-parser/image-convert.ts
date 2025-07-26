import { convert } from "./lib/cli_helpers";
import { ImageMode, OutputMode } from "./lib/enums";
import { glob } from "glob";
import sharp  from "sharp";
import fs, { writeFileSync } from 'fs'

const colorFormat = ImageMode["CF_INDEXED_8_BIT"];
const outputMode = OutputMode["C"];
const swapEndian = false;
const binaryFormat = colorFormat;


async function convertDir(
  directoryPath: string,
  idFunc: (file: string) => string,
  ignorePattern: string
) {
  
  const images = (await await glob(`${directoryPath}/**/*.jpg`)).filter(
    (i) => i.indexOf(ignorePattern) < 0
  );
  const results = [];
  let i=0;
  const ids={}

  console.warn(`Processing ${images.length} images`)
  for (const image of images) {
    const outId = idFunc(image);
    if (!outId) {
      continue;
    }

    if(ids[outId]){
      console.warn('Alreayd processed',outId,image,ids[outId])
      continue
    }
    try{
      
      
      await sharp(image).resize(360,360,{fit:"inside"}).toFile(`temp/temp.jpg`)

      const result = await convert("temp/temp.jpg", {
        cf: colorFormat,
        outputFormat: outputMode,
        binaryFormat,
        swapEndian,
        outName: `image_${outId}`,
        dith: false,
      });
      
      //remove the first 15 lvgl include lines
      results.push(result.toString().split("\n").slice(15).join('\n'));
      ids[outId]=image;
      console.warn(`Processed ${++i} images`)
    }catch(err){

    }
    
     
  }

  const lines=[
    '#include "image_resources.h"\n',
    ...results,
    'const lv_img_dsc_t* get_image_resource(int image_id){',
    '\tswitch(image_id){',
    ...Object.keys(ids).map(id=>`\t\tcase ${id}: return &image_${id};`),
    '\t}',
    `\treturn &image_${Object.keys(ids)[0]};`,
    '}'
  ]
  fs.writeFileSync('..\\main\\ui\\image_resources.c',lines.join('\n'))
  

}

convertDir(
  "C:\\audios",
  (file: string) => {
    return file.substring(file.lastIndexOf("[") + 1, file.lastIndexOf("]"));
  },
  "audio_files"
);

import fs from "fs";

import path from "path";
import * as csv from "fast-csv";

const baseDir = "c:\\audios\\";
const plexExport = "Library - Audios - All [1].csv";

const results = [];

function getIdFromFileName(file) {
  return file.substring(file.lastIndexOf("[") + 1, file.lastIndexOf("]"));
}

function getArtistDir(artistId) {
  const artistDirs = fs.readdirSync(baseDir);
  return artistDirs.find(
    (artistDir) => getIdFromFileName(artistDir) === artistId
  );
}

function getAlbumThumbnail(artistId, albumId) {
  const artistDir = getArtistDir(artistId);
  if (!artistDir) {
    return;
  }
  const albumThumbs = fs.readdirSync(path.join(baseDir, artistDir));
  const thumb = albumThumbs.find(
    (albumThumb) => getIdFromFileName(albumThumb) === albumId
  );
  if (thumb) {
    return getIdFromFileName(thumb);
  }
}

function getArtistThumbnail(artistId) {
  const artistDir = getArtistDir(artistId);
  if (!artistDir) {
    return;
  }

  const albumThumbs = fs.readdirSync(path.join(baseDir, artistDir));
  let thumb =
    albumThumbs.find(
      (albumThumb) => getIdFromFileName(albumThumb) === artistId
    ) || albumThumbs[0];

  if (thumb) {
    return getIdFromFileName(thumb);
  }
}

const favorites = [ "897", "3511", "3399", "496","1135", "745"];

const ignore = ['381', '3439'];

const artistMap = {
  3079: 3072,
  3091: 3072,
  2673: 3269,
  848: 745,
  3412: 496,
  1372: 1067,
  1070: 1067,
  574:3269,
};

const useAlbumThumb = ["3511","1135","3397","2953","3299"];

fs.createReadStream(path.join(baseDir, plexExport))
  .pipe(csv.parse({ headers: true }))
  .on("data", (data) => results.push(data))
  .on("end", () => {
    //a is artist id
    const albums = results
      .filter((r) => r["albums.title"])
      .map((a) => ({
        artistId: artistMap[a["albums.parentRatingKey"]] || a["albums.parentRatingKey"],
        title: a["albums.title"],
        id: a["albums.tracks.parentRatingKey"],
        thumb: a["albums.thumbFile"]
          ? getIdFromFileName(a["albums.thumbFile"])
          : getAlbumThumbnail(a.ratingKey, a["albums.tracks.parentRatingKey"]),
      }));

    //title,artistId,thumb
    const artists = results
      .filter((a) => a.type == "artist")
      .filter((a) => !artistMap[a.ratingKey])
      
      .map((a) => ({
        title: a.title,
        id: a.ratingKey,
        thumb:
          useAlbumThumb.indexOf(a.ratingKey) >= 0
            ? albums.find((album) => album.artistId === a.ratingKey).thumb
            : getArtistThumbnail(a.ratingKey),
      }))
      .filter(a=>ignore.indexOf(a.id)===-1)
      .sort((a, b) => {
        const aF = favorites.indexOf(a.id);
        const bF = favorites.indexOf(b.id);

        if(aF===bF){
            return 0
        }

        return bF - aF;
      });

    const tracks = results
      .filter((r) => r["albums.tracks.locations"])
      .map((a) => ({
        albumId: a["albums.tracks.parentRatingKey"],
        duration: a["albums.tracks.duration"],
        sortIndex: a["albums.tracks.index"],
        file: a["albums.tracks.locations"].replace("/media/", ""),
      }))
      //.sort((a, b) => a.sortIndex - b.sortIndex)
      //.sort((a, b) => a.albumId - b.albumId);

    /*const artistCSVStream = csv.format({ delimiter: "~" });
    artistCSVStream.pipe(
      fs.createWriteStream(path.join(baseDir, "artists.csv"))
    );
    artists.forEach((a) => artistCSVStream.write(a));
    artistCSVStream.end();

    const albumCSVStream = csv.format({ delimiter: "~" });
    albumCSVStream.pipe(fs.createWriteStream(path.join(baseDir, "albums.csv")));
    albums.forEach((a) => albumCSVStream.write(a));
    albumCSVStream.end();*/

    const trackCSVStream = csv.format({ delimiter: "~" });
    trackCSVStream.pipe(fs.createWriteStream(path.join(baseDir, "tracks.csv")));
    tracks.forEach((a) => trackCSVStream.write(a));
    trackCSVStream.end();
  });

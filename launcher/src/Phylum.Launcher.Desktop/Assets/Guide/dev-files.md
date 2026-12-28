# The packages

Darkspore keeps its data in a few large files with the ending .package, in the folder Data. The format is called DBPF and was also used in The Sims 2 and Spore. It works like a zip file. There is a list of entries, and each one says where its data begins, how long it is and whether it is compressed.

An entry has no file name. It has three numbers, for the type, the group and the entry itself. The number is calculated from the original name with a hash called FNV. This works in one direction only, so if you guess a name, you can check it, but you cannot get the name from the number.

We use these packages most:

- ServerData contains the compiled scripts and the settings of the enemy director.
- AssetData_Binary contains descriptions of heroes, enemies, items and levels.
- Levels contains the shapes of the levels.
- UI and PreBaked contain icons and pictures, which you see in this guide.

# Reading an unknown format

A binary file is a row of bytes, and the meaning is only known to the program that reads it. You can still find out a lot by looking.

1. Look at the first bytes. Many formats begin with a short word, for example DBPF, and PNG pictures contain the letters PNG.
2. Compare two similar files. What is the same is often structure, and what differs is content.
3. Look for numbers that make sense. A number near the start that equals the size of the file, or the number of entries, is a good sign.
4. Pay attention to the order of the bytes. The number 1 in four bytes is 01 00 00 00 on a normal computer, but some files store it as 00 00 00 01. Darkspore uses both.
5. Check your idea with all files and not only with one. If it fits a thousand entries, it is probably right.

In Python, a few lines are enough for a first look:

    import struct
    data = open("example.bin", "rb").read()
    print(data[:4])
    print(struct.unpack_from("<II", data, 4))

The characters "<II" mean two whole numbers of four bytes each, with the small byte first. For the other order, you write ">II".

# Walls that did not stop anything

In early versions, shots flew through walls. The server knew where enemies could walk, but it had no idea of walls. The shapes were in the Levels package the whole time, in the format of PhysX, the library that the game uses for physics.

One type of entry contains the corners and faces of a body, another one says where it stands in the level. The script wall_shapes.py puts both together and writes a simple file for the server. The top of the script describes the format, byte by byte.

# Who reads the files for you

For players, the launcher does all of this. At the first start it reads the packages, writes what the server needs into its own folder and leaves the game's files as they are. The code is in the folder GameData of the launcher's Infrastructure project.

It reads the packages with AssetData.Parser, a library in the folder vendor.

Whatever comes out of these files belongs to EA. We never put it into the repository, and this guide reads its pictures from your own copy of the game.

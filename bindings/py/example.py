import re
from sys import argv
from dabu import parse

regex = r'^(System\.|Mono\.|.*_Microsoft|Microsoft|Xamarin|mscorlib|Newtonsoft|Java.Interop)'

if __name__ == "__main__":

    blob = None 
    manifest = None 
    manifest_data = None
    assemblies = None

    if (len(argv) - 1) < 1:
        print("{} <blob path> <manifest path (optional)>".format(argv[0]));
        exit(0);

    blob = argv[1]

    if (len(argv) - 1) >= 2:
        with open(argv[2], "rb") as f:
            manifest_data = f.read()

    pattern = re.compile(regex)
    blob_data = None

    with open(blob, "rb") as f:
        blob_data = f.read()

    if (manifest_data):
        assemblies = parse(blob_data, manifest_data)
    else:
        assemblies = parse(blob_data)

    print(f"{'Hash 32':<12}{'Hash 64':<20}{'Blob ID':<9}{'Blob idx':<10}Name")

    for asm in assemblies:
        print(
            f"{asm['hash32']:#010x}  "
            f"{asm['hash64']:#018x}  "
            f"{asm['blob_id']:03d}      "
            f"{asm['blob_index']:04d}      "
            f"{asm['assembly_name'] or 'N/A'}"
        )
        if asm['assembly_name']:
            name = asm['assembly_name'].replace("/","_")
            with open(f"./output/{name}.dll", "wb") as f:
                f.write(asm['data']);

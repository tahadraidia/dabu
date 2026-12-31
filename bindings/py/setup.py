from setuptools import setup, Extension

setup(
    name="dabu",
    version="1.0",
    ext_modules=[
        Extension(
            "dabu",
            sources=[
            "dabu_py.c",
            "../../thirdparty/lz4/lz4.c",
            "../../src/dabu.c",
            "../../src/dabu_lz4.c"
            ],
            include_dirs=[
                "../../include",
                "../../thirdparty/lz4",
            ],
            ),
    ],
)


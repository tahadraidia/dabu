#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <stdbool.h>

#include "../dabu.h"

static PyObject* dabu_py_parse(PyObject* self, PyObject* args) {

    dabu_ctx *ctx           = NULL;
    dabu_err err            = DABU_OK;
    Py_buffer blob          = { 0 };
    Py_buffer manifest      = { 0 };
    PyObject *manifest_obj	= Py_None;
    PyObject *result        = Py_None;
    bool has_manifest       = false;

    if (!PyArg_ParseTuple(args, "y*|O:dabu_py_parse", &blob, &manifest_obj)) {
        return NULL;
    }

    if (manifest_obj != Py_None) 
    {
        if (PyObject_GetBuffer(manifest_obj,
                &manifest,
                PyBUF_SIMPLE) < 0)
        {
            PyBuffer_Release(&blob);
            return NULL;
        }
    }

    has_manifest = manifest.obj != NULL;

    err = dabu_parse(
        &ctx,
        blob.buf,
        (size_t)blob.len,
        has_manifest ? manifest.buf : NULL,
        has_manifest ? (size_t)blob.len : 0
    ); 


    if (err != DABU_OK)
    {
        PyErr_Format(PyExc_RuntimeError,
            "dabu_parse failed: %d", (int)err);
        goto cleanup;
    }

    result = PyList_New(0);

    if (!result)
        goto cleanup;

    size_t count = ctx->count;
    for (
        size_t i = 0; 
        i < count;
        i++
    )
    {

        PyObject *entry = Py_BuildValue(
            "{s:I,s:K,s:s,s:K,s:K,s:y#}",
            "hash32",        (unsigned int)ctx->assemblies[i].hash32,
            "hash64",        (unsigned long long)ctx->assemblies[i].hash64,
            "assembly_name", has_manifest ? ctx->assemblies[i].name : NULL,
            "blob_id",       (unsigned long long)ctx->assemblies[i].blob_id,
            "blob_index",    (unsigned long long)ctx->assemblies[i].blob_idx,
            "data",          (const char *)ctx->assemblies[i].data, (Py_ssize_t)ctx->assemblies[i].size
        );

        if (!entry)
        {
            Py_CLEAR(result);
            goto cleanup;
        }

        int status = PyList_Append(result, entry);

        Py_DECREF(entry);

        if (status < 0)
        {
            Py_CLEAR(result);
            goto cleanup;
        }

    }

cleanup:

    if (ctx)
        dabu_free(&ctx);

    if (has_manifest)
        PyBuffer_Release(&manifest);

    PyBuffer_Release(&blob);

    return result;
}

static PyMethodDef methods[] = {
    {"parse", dabu_py_parse, METH_VARARGS, "Unpacks DLLs from the assemblies.blob file and returns a list of DLLs, or an empty list on failure."},
    {NULL, NULL, 0, NULL}
};

static struct PyModuleDef module = {
    PyModuleDef_HEAD_INIT,
    "dabu",
    ".NET Xamarin/MAUI assemblies blob unpacker module written in C",
    -1,
    methods
};

PyMODINIT_FUNC PyInit_dabu(void) {
    return PyModule_Create(&module);
}


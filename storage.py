import math
import numpy as np
import numpy.typing as npt
import numcodecs.blosc as ncb
import numcodecs.zstd as nzstd
from queue import Queue, Empty
import time
from threading import Thread, Event
import tqdm
from typing import Dict, override
from typing import Any, TypeGuard, NamedTuple, cast
import zarr
from zarr.abc.codec import BytesBytesCodec
from zarr.codecs import BloscCodec

class DataField(NamedTuple):
    dim: list[int]
    chunk_dim: int
    dtype: list[npt.DTypeLike]
    preferred_dtype: list[npt.DTypeLike] | None = None
    compr: Any = None

FAST_COMPRESSION = nzstd.Zstd(level=5)
TRACE_COMPRESSION = BloscCodec(cname="zstd", clevel=9, shuffle="shuffle")

COMMON_FIELDS: dict[str, DataField] = {
    "traces": DataField(
        [0, 0], 1,
        [np.int16, np.float32, np.float64], [np.float32, np.int16],
        TRACE_COMPRESSION),
}

COMMON_ATTRIBUTES: dict[str, list[type]] = {
    "info": [str],
    "exe": [str],
    "board": [str],
    "scope": [str],
    "sample-rate": [int, float],
    "toffset": [float],
    "tlength": [float],
}

COMPRESSED_KEYS = {
    "traces": BloscCodec(cname="zstd", clevel=9, shuffle="shuffle")
}

DEFAULT_CHUNK_SIZE = 10*2**20 # 10MB
DEFAULT_MAX_MEMORY = 1*2**30  # 1GB


class StorageThread(Thread):

    def __init__(self, group:zarr.Group, chunk_size:int = DEFAULT_CHUNK_SIZE,
                 compr:Dict[str,BytesBytesCodec] = COMPRESSED_KEYS,
                 overwrite:bool = False):
        super(StorageThread, self).__init__()
        self._queue: Queue[Dict[str,npt.NDArray]] = Queue()
        self._stopevt = Event()
        self._finishevt = Event()
        self._group = group
        self._chunk_size = chunk_size
        self._compr = compr
        self._overwrite = overwrite

    @override
    def run(self):
        ncb.use_threads = True
        # ncb.set_nthreads(8)
        grp = self._group
        arrays = {}
        bufs: Dict[str, list[npt.NDArray]] = {}
        nrows: Dict[str, int] = {}
        while not self._stopevt.is_set():
            try:
                if self._finishevt.is_set() and self._queue.empty():
                    self._stopevt.set()
                    break
                arr = self._queue.get(timeout=2)
                for k, v in arr.items():
                    # Not jet initialiazed, create array and buffer
                    if len(v.shape) == 1:
                        v = v.reshape((v.shape[0], 1))
                    if k not in arrays:
                        n = max(1, self._chunk_size // v[0].nbytes)
                        nrows[k] = ((n + v.shape[0]) // v.shape[0]) * v.shape[0]
                        bufs[k] = []
                        arrays[k] = grp.create_array(k, shape=(0, *v.shape[1:]),
                                                     chunks=(nrows[k], *v.shape[1:]),
                                                     dtype=v.dtype,
                                                     overwrite=self._overwrite,
                                                     compressors=self._compr.get(k))
                    # Append to buffer, and if chunk is full, dump to disk
                    bufs[k].append(v)
                    if sum(b.shape[0] for b in bufs[k]) >= nrows[k]:
                        arrays[k].append(np.concatenate(bufs[k]))
                        bufs[k] = []
            except Empty:
                pass
        for k, v in bufs.items():
            if v:
                arrays[k].append(np.concatenate(v))

    def hardstop(self):
        self._stopevt.set()

    @override
    def join(self, timeout=None):
        self._finishevt.set()
        n = self._queue.qsize()
        if not n:
            super(StorageThread, self).join()
            return
        with tqdm.tqdm(total=n, desc="Storing", unit="trace", dynamic_ncols=True) as pb:
            pb.write("Storing remaining traces")
            while not self._queue.empty():
                nn = self._queue.qsize()
                pb.update(n - nn)
                n = nn
                time.sleep(0.1)
            pb.update(n)
        super(StorageThread, self).join(timeout)

    def store(self, **arrays):
        return self._queue.put(dict(arrays))


def rechunk(infile:zarr.Group, outfile:zarr.Group,
            fields:dict[str, DataField], attrs:dict[str, list[type]],
            chunk_size:int = DEFAULT_CHUNK_SIZE,
            max_memory:int = DEFAULT_MAX_MEMORY):
    check_measurement(infile, fields=fields, attrs=attrs)
    for k, v in infile.attrs.items():
        outfile.attrs[k] = v
    for k, f in fields.items():
        arr = cast(zarr.Array, infile[k])
        dtype = arr.dtype
        if f.preferred_dtype is not None and arr.dtype not in f.preferred_dtype:
            print(f"Converting {k} to {f.preferred_dtype[0]}")
            dtype = np.dtype(f.preferred_dtype[0])
        if f.chunk_dim < 0:
            outfile.create_array(k, data=np.asarray(arr[...], dtype=dtype),
                                 compressors=f.compr, overwrite=True)
            continue
        columnsize = math.prod(d for i, d in enumerate(arr.shape) if i != f.chunk_dim) * dtype.itemsize
        store_chunk_cols = max(1, chunk_size // columnsize)
        chunks = tuple(store_chunk_cols if i == f.chunk_dim else d for i, d in enumerate(arr.shape))
        print(f"Rechunking field \"{k}\" to {chunks}")
        target = outfile.create_array(k, shape=arr.shape, dtype=dtype, chunks=chunks,
                                      compressors=f.compr, overwrite=True)
        # Copy in slabs of whole target chunks that fit in max_memory.
        load_cols = max(1, max_memory // columnsize) // store_chunk_cols * store_chunk_cols
        load_cols = max(store_chunk_cols, load_cols)
        idx = [slice(None)] * len(arr.shape)
        for c in tqdm.trange(0, arr.shape[f.chunk_dim], load_cols, unit="slab", dynamic_ncols=True,
                             disable=load_cols >= arr.shape[f.chunk_dim]):
            idx[f.chunk_dim] = slice(c, c + load_cols)
            target[tuple(idx)] = np.asarray(arr[tuple(idx)], dtype=dtype)

class MeasurementException(Exception):
    pass


def open_measurement(filename:str, *,
                     fields:dict[str, DataField]  = COMMON_FIELDS,
                     attrs: dict[str, list[type]] = COMMON_ATTRIBUTES) -> zarr.Group:
    group = zarr.open(filename, mode="r+")
    if not isinstance(group, zarr.Group) or not check_measurement(group, fields=fields, attrs=attrs):
        raise MeasurementException(f"\"{filename}\" it not a measurement")
    return group


def ismeasurement(group:Any, *,
                  fields:dict[str, DataField]  = COMMON_FIELDS,
                  attrs: dict[str, list[type]] = COMMON_ATTRIBUTES) -> TypeGuard[zarr.Group]:
    try:
        return check_measurement(group, fields=fields, attrs=attrs)
    except MeasurementException:
        return False


def check_measurement(group:Any, *,
                      fields:dict[str, DataField]  = COMMON_FIELDS,
                      attrs: dict[str, list[type]] = COMMON_ATTRIBUTES) -> TypeGuard[zarr.Group]:
    "Check if zarr group contains all fields of a measurement"
    if not isinstance(group, zarr.Group):
        raise MeasurementException("Not a Zarr group")
    # Should contain all necessary attributes
    for k, types in attrs.items():
        if k not in group.attrs:
            raise MeasurementException(f"Attribute \"{k}\" missing")
        if not any(isinstance(group.attrs[k], t) for t in types):
            raise MeasurementException(f"Attribute \"{k}\" of wrong type")
    # Should contain all necessary properties
    rdim: dict[int,int] = {}
    for k, f in fields.items():
        if k not in group or not isinstance(group[k], zarr.Array):
            raise MeasurementException(f"Field \"{k}\" missing")
        arr = group[k]
        if len(arr.shape) != len(f.dim):
            raise MeasurementException(f"Field \"{k}\" of wrong shape")
        for i, d in enumerate(f.dim):
            if d < 0:
                continue
            elif d == 0:
                if i not in rdim:
                    rdim[i] = cast(int, arr.shape[i])
                elif rdim[i] != arr.shape[i]:
                    raise MeasurementException(f"Field \"{k}\" dimension {i} should be {rdim[i]}")
            elif d != arr.shape[i]:
                raise MeasurementException(f"Field \"{k}\" dimension {i} should be {d}")
        if not any(np.issubdtype(arr.dtype, t) for t in f.dtype):
            raise MeasurementException(f"Field \"{k}\" of wrong type")
    return True


def open_rechunked(filename:str, *,
                   fields:dict[str, DataField]  = COMMON_FIELDS,
                   attrs: dict[str, list[type]] = COMMON_ATTRIBUTES) -> zarr.Group:
    group = zarr.open(filename, mode="r+")
    if not isinstance(group, zarr.Group) or not check_rechunked(group, fields=fields, attrs=attrs):
        raise MeasurementException(f"\"{filename}\" it not a measurement")
    return group


def isrechunked(group:Any, *,
                fields:dict[str, DataField]  = COMMON_FIELDS,
                attrs: dict[str, list[type]] = COMMON_ATTRIBUTES) -> TypeGuard[zarr.Group]:
    try:
        return check_rechunked(group, fields=fields, attrs=attrs)
    except MeasurementException:
        return False


def check_rechunked(group:Any, *,
                    fields:dict[str, DataField]  = COMMON_FIELDS,
                    attrs: dict[str, list[type]] = COMMON_ATTRIBUTES) -> TypeGuard[zarr.Group]:
    check_measurement(group, fields=fields, attrs=attrs)
    for k, f in fields.items():
        if f.chunk_dim < 0:
            continue
        arr = cast(zarr.Array, group[k])
        for i, d in enumerate(arr.shape):
            if i != f.chunk_dim and d != arr.chunks[i]:
                raise MeasurementException(f"Field \"{k}\" should not be chunked along dimension {i}")
    return True

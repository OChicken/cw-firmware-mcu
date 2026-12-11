import numpy as np
import numpy.typing as npt
import numcodecs.blosc as ncb
from queue import Queue, Empty
import time
from threading import Thread, Event
import tqdm
from typing import Dict, override
import zarr
from zarr.abc.codec import BytesBytesCodec
from zarr.codecs import BloscCodec


COMPRESSED_KEYS = {
    "traces": BloscCodec(cname="zstd", clevel=9, shuffle="shuffle")
}


class StorageThread(Thread):

    def __init__(self, group:zarr.Group, chunk_size:int = 10*2**20,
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

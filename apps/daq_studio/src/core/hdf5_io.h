/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */


#pragma once

#include <QString>

#include <memory>
#include <vector>

#include "core/file_reader.h"
#include "core/record_writers.h"

namespace daq_studio
{

// True when this build contains HDF5 support (CMake option DAQ_STUDIO_ENABLE_HDF5 and a usable HDF5 library).
bool hdf5Supported();

// Layout of a .h5 recording (readable with MATLAB h5read/h5info, Python h5py, HDFView):
//   /channels/<name>/time    float64 seconds since the recording's time zero
//   /channels/<name>/value   float64, NaN where samples are missing
//   attributes of each channel group: name, unit, sample_rate
//   attributes of the file root: format = "daq-studio-recording", start_unix_time
// Returns nullptr when HDF5 is not available.
std::unique_ptr<RecordWriter> makeHdf5Writer();

QString readHdf5Recording(const QString& path, std::vector<LoadedChannel>& channels);

}  // namespace daq_studio

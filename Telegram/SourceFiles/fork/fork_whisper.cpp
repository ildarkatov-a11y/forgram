/*
This file is part of Forgram (custom Telegram Desktop fork),
for license and copyright information please follow:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "fork/fork_whisper.h"

#include "fork/fork_settings.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QMetaObject>
#include <QtCore/QProcess>
#include <QtCore/QStandardPaths>
#include <QtCore/QUuid>
#include <QtWidgets/QApplication>

#include <cstdint>
#include <thread>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}

namespace Fork::Whisper {
namespace {

bool DecodeToWav16kMono(const QString &inputPath, const QString &outputWavPath, QString *errorOut) {
	AVFormatContext *fmtCtx = nullptr;
	const auto inputUtf8 = inputPath.toUtf8();
	if (avformat_open_input(&fmtCtx, inputUtf8.constData(), nullptr, nullptr) < 0) {
		if (errorOut) *errorOut = u"Не удалось открыть аудиофайл."_q;
		return false;
	}
	struct Cleanup {
		AVFormatContext **fmt;
		AVCodecContext **codec;
		SwrContext **swr;
		AVFrame **frame;
		AVPacket **pkt;
		~Cleanup() {
			if (*pkt) av_packet_free(pkt);
			if (*frame) av_frame_free(frame);
			if (*swr) swr_free(swr);
			if (*codec) avcodec_free_context(codec);
			if (*fmt) avformat_close_input(fmt);
		}
	};
	AVCodecContext *codecCtx = nullptr;
	SwrContext *swrCtx = nullptr;
	AVFrame *frame = nullptr;
	AVPacket *pkt = nullptr;
	Cleanup cleanup{ &fmtCtx, &codecCtx, &swrCtx, &frame, &pkt };

	if (avformat_find_stream_info(fmtCtx, nullptr) < 0) {
		if (errorOut) *errorOut = u"Не удалось прочитать аудиопоток."_q;
		return false;
	}
	int streamIdx = -1;
	for (unsigned i = 0; i < fmtCtx->nb_streams; ++i) {
		if (fmtCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
			streamIdx = int(i);
			break;
		}
	}
	if (streamIdx < 0) {
		if (errorOut) *errorOut = u"В файле нет аудиодорожки."_q;
		return false;
	}
	const auto *par = fmtCtx->streams[streamIdx]->codecpar;
	const auto *decoder = avcodec_find_decoder(par->codec_id);
	if (!decoder) {
		if (errorOut) *errorOut = u"Кодек аудио не поддерживается."_q;
		return false;
	}
	codecCtx = avcodec_alloc_context3(decoder);
	if (!codecCtx || avcodec_parameters_to_context(codecCtx, par) < 0
		|| avcodec_open2(codecCtx, decoder, nullptr) < 0) {
		if (errorOut) *errorOut = u"Не удалось инициализировать декодер аудио."_q;
		return false;
	}

	AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_MONO;
	AVChannelLayout inLayout = codecCtx->ch_layout;
	if (inLayout.nb_channels <= 0) {
		av_channel_layout_default(&inLayout, 1);
	}
	if (swr_alloc_set_opts2(
			&swrCtx,
			&outLayout,
			AV_SAMPLE_FMT_S16,
			16000,
			&inLayout,
			codecCtx->sample_fmt,
			codecCtx->sample_rate,
			0,
			nullptr) < 0 || swr_init(swrCtx) < 0) {
		if (errorOut) *errorOut = u"Не удалось настроить ресемплер 16 кГц."_q;
		return false;
	}

	frame = av_frame_alloc();
	pkt = av_packet_alloc();
	std::vector<int16_t> pcm;
	pcm.reserve(16000 * 10);

	auto drainFrame = [&] {
		const int maxOut = int(av_rescale_rnd(
			swr_get_delay(swrCtx, codecCtx->sample_rate) + frame->nb_samples,
			16000,
			codecCtx->sample_rate,
			AV_ROUND_UP));
		if (maxOut <= 0) {
			return;
		}
		std::vector<int16_t> tmp(maxOut);
		uint8_t *outPtr[1] = { reinterpret_cast<uint8_t*>(tmp.data()) };
		const int converted = swr_convert(
			swrCtx,
			outPtr,
			maxOut,
			const_cast<const uint8_t**>(frame->extended_data),
			frame->nb_samples);
		if (converted > 0) {
			pcm.insert(pcm.end(), tmp.begin(), tmp.begin() + converted);
		}
	};

	while (av_read_frame(fmtCtx, pkt) >= 0) {
		if (pkt->stream_index == streamIdx) {
			if (avcodec_send_packet(codecCtx, pkt) >= 0) {
				while (avcodec_receive_frame(codecCtx, frame) == 0) {
					drainFrame();
				}
			}
		}
		av_packet_unref(pkt);
	}
	avcodec_send_packet(codecCtx, nullptr);
	while (avcodec_receive_frame(codecCtx, frame) == 0) {
		drainFrame();
	}

	if (pcm.empty()) {
		if (errorOut) *errorOut = u"Аудиодорожка пуста."_q;
		return false;
	}

	QFile out(outputWavPath);
	if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		if (errorOut) *errorOut = u"Не удалось записать временный WAV."_q;
		return false;
	}
	const uint32_t dataBytes = uint32_t(pcm.size() * sizeof(int16_t));
	const uint32_t riffSize = 36 + dataBytes;
	const uint16_t audioFormat = 1;
	const uint16_t numChannels = 1;
	const uint32_t sampleRate = 16000;
	const uint32_t byteRate = sampleRate * numChannels * 2;
	const uint16_t blockAlign = numChannels * 2;
	const uint16_t bitsPerSample = 16;
	const uint32_t fmtChunkSize = 16;

	out.write("RIFF", 4);
	out.write(reinterpret_cast<const char*>(&riffSize), 4);
	out.write("WAVE", 4);
	out.write("fmt ", 4);
	out.write(reinterpret_cast<const char*>(&fmtChunkSize), 4);
	out.write(reinterpret_cast<const char*>(&audioFormat), 2);
	out.write(reinterpret_cast<const char*>(&numChannels), 2);
	out.write(reinterpret_cast<const char*>(&sampleRate), 4);
	out.write(reinterpret_cast<const char*>(&byteRate), 4);
	out.write(reinterpret_cast<const char*>(&blockAlign), 2);
	out.write(reinterpret_cast<const char*>(&bitsPerSample), 2);
	out.write("data", 4);
	out.write(reinterpret_cast<const char*>(&dataBytes), 4);
	out.write(reinterpret_cast<const char*>(pcm.data()), dataBytes);
	out.close();
	return true;
}

void PostToUi(std::function<void()> fn) {
	if (const auto app = QApplication::instance()) {
		QMetaObject::invokeMethod(app, std::move(fn), Qt::QueuedConnection);
	}
}

} // namespace

QString WhisperDirPath() {
	const auto baseDir = QFileInfo(Fork::Settings::SettingsFilePath()).absolutePath();
	return baseDir + u"/forgram_whisper"_q;
}

QString BinaryPath() {
	const auto dir = WhisperDirPath();
#ifdef Q_OS_WIN
	const auto primary = dir + u"/whisper-cli.exe"_q;
	if (QFile::exists(primary)) return primary;
	const auto alt = dir + u"/main.exe"_q;
	if (QFile::exists(alt)) return alt;
	return primary;
#else
	const auto primary = dir + u"/whisper-cli"_q;
	if (QFile::exists(primary)) return primary;
	const auto inPath = QStandardPaths::findExecutable(u"whisper-cli"_q);
	return inPath.isEmpty() ? primary : inPath;
#endif
}

QString ModelPath() {
	const auto dir = WhisperDirPath();
	const auto baseModel = dir + u"/ggml-base.bin"_q;
	if (QFile::exists(baseModel)) return baseModel;
	const auto tinyModel = dir + u"/ggml-tiny.bin"_q;
	if (QFile::exists(tinyModel)) return tinyModel;
	return baseModel;
}

bool IsReady() {
	return QFile::exists(BinaryPath()) && QFile::exists(ModelPath());
}

QString StatusText() {
	const auto hasBin = QFile::exists(BinaryPath());
	const auto hasModel = QFile::exists(ModelPath());
	if (hasBin && hasModel) {
		return u"Готов к работе (локально)"_q;
	}
	if (!hasBin && !hasModel) {
		return u"Не установлен (~145 МБ)"_q;
	}
	return hasBin ? u"Нет модели ggml-base.bin"_q : u"Нет whisper-cli"_q;
}

void InstallAsync(
		std::function<void(QString)> onProgress,
		std::function<void(bool, QString)> onDone) {
	const auto dir = WhisperDirPath();
	QDir().mkpath(dir);

	std::thread([dir, onProgress = std::move(onProgress), onDone = std::move(onDone)] {
		auto report = [&](const QString &msg) {
			if (onProgress) {
				PostToUi([onProgress, msg] { onProgress(msg); });
			}
		};
		auto finish = [&](bool ok, const QString &msg) {
			if (onDone) {
				PostToUi([onDone, ok, msg] { onDone(ok, msg); });
			}
		};

#ifdef Q_OS_WIN
		const auto binTarget = dir + u"/whisper-cli.exe"_q;
		if (!QFile::exists(binTarget)) {
			report(u"Скачивание whisper.cpp (Windows x64)..."_q);
			const auto zipPath = dir + u"/whisper-bin-x64.zip"_q;
			QProcess curlBin;
			curlBin.start(u"curl.exe"_q, {
				u"-fSL"_q,
				u"--retry"_q, u"2"_q,
				u"-o"_q, zipPath,
				u"https://github.com/ggml-org/whisper.cpp/releases/latest/download/whisper-bin-x64.zip"_q,
			});
			if (!curlBin.waitForFinished(180000) || curlBin.exitCode() != 0) {
				finish(false, u"Не удалось скачать whisper-bin-x64.zip с GitHub."_q);
				return;
			}
			report(u"Распаковка whisper-cli..."_q);
			QProcess tar;
			tar.start(u"tar.exe"_q, { u"-xf"_q, zipPath, u"-C"_q, dir });
			tar.waitForFinished(60000);
			QFile::remove(zipPath);
			// Flatten Release/ subfolder if archive extracted into Release/
			const auto relBin = dir + u"/Release/whisper-cli.exe"_q;
			if (!QFile::exists(binTarget) && QFile::exists(relBin)) {
				const QDir relDir(dir + u"/Release"_q);
				for (const auto &fi : relDir.entryInfoList(QDir::Files)) {
					const auto dst = dir + u"/"_q + fi.fileName();
					QFile::remove(dst);
					QFile::copy(fi.absoluteFilePath(), dst);
				}
			}
		}
#endif

		const auto modelTarget = dir + u"/ggml-base.bin"_q;
		if (!QFile::exists(modelTarget)) {
			report(u"Скачивание модели ggml-base.bin (~142 МБ)..."_q);
			const auto tmpModel = modelTarget + u".part"_q;
			QProcess curlModel;
			curlModel.start(
#ifdef Q_OS_WIN
				u"curl.exe"_q,
#else
				u"curl"_q,
#endif
				{
					u"-fSL"_q,
					u"--retry"_q, u"2"_q,
					u"-o"_q, tmpModel,
					u"https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin"_q,
				});
			if (!curlModel.waitForFinished(600000) || curlModel.exitCode() != 0) {
				QFile::remove(tmpModel);
				finish(false, u"Не удалось скачать модель ggml-base.bin."_q);
				return;
			}
			QFile::remove(modelTarget);
			QFile::rename(tmpModel, modelTarget);
		}

		if (IsReady()) {
			finish(true, u"Whisper установлен и готов к локальной расшифровке!"_q);
		} else {
			finish(false, u"Установка неполная — проверьте папку forgram_whisper."_q);
		}
	}).detach();
}

void TranscribeMediaAsync(
		const QString &mediaPath,
		std::function<void(bool, QString)> onDone) {
	if (!IsReady()) {
		if (onDone) {
			onDone(false, u"Whisper ещё не установлен. Откройте Настройки → Forgram → Плагины и нажмите «Скачать Whisper»."_q);
		}
		return;
	}
	const auto bin = BinaryPath();
	const auto model = ModelPath();
	const auto dir = WhisperDirPath();

	std::thread([mediaPath, bin, model, dir, onDone = std::move(onDone)] {
		auto finish = [&](bool ok, const QString &text) {
			if (onDone) {
				PostToUi([onDone, ok, text] { onDone(ok, text); });
			}
		};

		const auto tempWav = dir + u"/tmp_"_q
			+ QUuid::createUuid().toString(QUuid::Id128) + u".wav"_q;
		QString decodeErr;
		if (!DecodeToWav16kMono(mediaPath, tempWav, &decodeErr)) {
			QFile::remove(tempWav);
			finish(false, decodeErr.isEmpty() ? u"Ошибка декодирования аудио."_q : decodeErr);
			return;
		}

		QProcess proc;
		proc.setWorkingDirectory(dir);
		proc.start(bin, {
			u"-m"_q, model,
			u"-l"_q, u"auto"_q,
			u"-nt"_q,
			u"-np"_q,
			u"-t"_q, u"4"_q,
			u"-f"_q, tempWav,
		});
		const auto finished = proc.waitForFinished(120000);
		QFile::remove(tempWav);
		if (!finished) {
			proc.kill();
			finish(false, u"Превышено время ожидания расшифровки Whisper."_q);
			return;
		}
		if (proc.exitCode() != 0) {
			const auto errOut = QString::fromUtf8(proc.readAllStandardError()).trimmed();
			finish(false, errOut.isEmpty()
				? u"Whisper завершился с ошибкой."_q
				: errOut.left(400));
			return;
		}
		const auto text = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
		if (text.isEmpty()) {
			finish(false, u"Речь не распознана (возможно, в записи тишина)."_q);
			return;
		}
		finish(true, text);
	}).detach();
}

} // namespace Fork::Whisper

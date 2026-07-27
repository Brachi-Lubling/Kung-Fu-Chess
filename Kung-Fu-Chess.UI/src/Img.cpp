#include "Img.h"

#include <stdexcept>
#include <vector>

namespace {

cv::Size uniform_fit(int src_w, int src_h, int target_w, int target_h) {
    double scale = std::min(static_cast<double>(target_w) / src_w, static_cast<double>(target_h) / src_h);
    return cv::Size(static_cast<int>(src_w * scale), static_cast<int>(src_h * scale));
}

}

Img::Img() {
}

Img Img::blank(int width, int height, const cv::Scalar& color) {
    Img img;
    img.img_ = cv::Mat(height, width, CV_8UC4, color);
    return img;
}

Img& Img::read(const std::string& path,
               const std::pair<int, int>& size,
               bool keep_aspect,
               int interpolation) {
    img_ = cv::imread(path, cv::IMREAD_UNCHANGED);
    if (img_.empty()) {
        throw std::runtime_error("Cannot load image: " + path);
    }

    if (size.first != 0 && size.second != 0) {
        int target_w = size.first;
        int target_h = size.second;
        int h = img_.rows;
        int w = img_.cols;

        cv::Size target = keep_aspect ? uniform_fit(w, h, target_w, target_h) : cv::Size(target_w, target_h);
        cv::resize(img_, img_, target, 0, 0, interpolation);
    }

    return *this;
}

void Img::draw_on(Img& other_img, int x, int y) {
    if (img_.empty() || other_img.img_.empty()) {
        throw std::runtime_error("Both images must be loaded before drawing.");
    }

    cv::Mat source_img = img_;
    cv::Mat target_img = other_img.img_;

    if (source_img.channels() != target_img.channels()) {
        if (source_img.channels() == 3 && target_img.channels() == 4) {
            cv::cvtColor(source_img, source_img, cv::COLOR_BGR2BGRA);
        } else if (source_img.channels() == 4 && target_img.channels() == 3) {
            cv::cvtColor(source_img, source_img, cv::COLOR_BGRA2BGR);
        }
    }

    int h = source_img.rows;
    int w = source_img.cols;
    int H = target_img.rows;
    int W = target_img.cols;

    if (y + h > H || x + w > W) {
        throw std::runtime_error("Image does not fit at the specified position.");
    }

    cv::Mat roi = target_img(cv::Rect(x, y, w, h));

    if (source_img.channels() != 4) {
        source_img.copyTo(roi);
        return;
    }

    const int target_channels = roi.channels();
    for (int row = 0; row < h; ++row) {
        const uchar* source_pixel = source_img.ptr<uchar>(row);
        uchar* target_pixel = roi.ptr<uchar>(row);

        for (int col = 0; col < w; ++col) {
            const int alpha = source_pixel[3];
            for (int channel = 0; channel < 3; ++channel) {
                target_pixel[channel] = static_cast<uchar>(
                    (source_pixel[channel] * alpha + target_pixel[channel] * (255 - alpha) + 127) / 255);
            }
            source_pixel += 4;
            target_pixel += target_channels;
        }
    }
}

void Img::put_text(const std::string& txt, int x, int y, double font_size,
                    const cv::Scalar& color, int thickness) {
    if (img_.empty()) {
        throw std::runtime_error("Image not loaded.");
    }

    cv::putText(img_, txt, cv::Point(x, y),
                cv::FONT_HERSHEY_SIMPLEX, font_size,
                color, thickness, cv::LINE_AA);
}

void Img::draw_rectangle(int x, int y, int width, int height, const cv::Scalar& color, int thickness) {
    if (img_.empty()) {
        throw std::runtime_error("Image not loaded.");
    }

    cv::rectangle(img_, cv::Rect(x, y, width, height), color, thickness);
}

void Img::resize(int width, int height, bool keep_aspect, int interpolation) {
    if (img_.empty()) {
        throw std::runtime_error("Image not loaded.");
    }

    cv::Size target = keep_aspect ? uniform_fit(img_.cols, img_.rows, width, height) : cv::Size(width, height);
    cv::resize(img_, img_, target, 0, 0, interpolation);
}

Img Img::clone() const {
    Img copy;
    copy.img_ = img_.clone();
    return copy;
}

void Img::show() {
    if (img_.empty()) {
        throw std::runtime_error("Image not loaded.");
    }

    cv::imshow("Image", img_);
    cv::waitKey(0);
    cv::destroyAllWindows();
}

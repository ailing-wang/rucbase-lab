/* Copyright (c) 2023 Renmin University of China
RMDB is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
        http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "rm_scan.h"
#include "rm_file_handle.h"

/**
 * @brief 初始化file_handle和rid
 * @param file_handle
 */
RmScan::RmScan(const RmFileHandle *file_handle) : file_handle_(file_handle) {
    // 初始化rid，指向第一个存放了记录的位置
    rid_.page_no = RM_FIRST_RECORD_PAGE;
    rid_.slot_no = -1;
    
    // 找到第一个有效记录
    next();
}

/**
 * @brief 找到文件中下一个存放了记录的位置
 */
void RmScan::next() {
    // 如果已经到达末尾，直接返回
    if (is_end()) {
        return;
    }
    
    const RmFileHdr& file_hdr = file_handle_->file_hdr_;
    
    // 1. 在当前页面查找下一个有记录的slot
    if (rid_.page_no != RM_NO_PAGE) {
        try {
            RmPageHandle page_handle = file_handle_->fetch_page_handle(rid_.page_no);
            
            // 查找下一个为1的bit
            int next_slot = Bitmap::next_bit(true, page_handle.bitmap, file_hdr.num_records_per_page, rid_.slot_no);
            
            if (next_slot < file_hdr.num_records_per_page) {
                // 当前页面找到有效记录
                rid_.slot_no = next_slot;
                file_handle_->buffer_pool_manager_->unpin_page(PageId{file_handle_->fd_, rid_.page_no}, false);
                return;
            }
            
            // 当前页面没有更多记录，unpin页面
            file_handle_->buffer_pool_manager_->unpin_page(PageId{file_handle_->fd_, rid_.page_no}, false);
        } catch (...) {
            // 页面不存在，继续查找下一页
        }
    }
    
    // 2. 当前页面没有更多记录，查找下一个页面
    rid_.page_no++;
    
    // 遍历剩余页面
    while (rid_.page_no < file_hdr.num_pages) {
        try {
            RmPageHandle page_handle = file_handle_->fetch_page_handle(rid_.page_no);
            
            // 查找第一个为1的bit
            int first_slot = Bitmap::first_bit(true, page_handle.bitmap, file_hdr.num_records_per_page);
            
            if (first_slot < file_hdr.num_records_per_page) {
                // 找到有效记录
                rid_.slot_no = first_slot;
                file_handle_->buffer_pool_manager_->unpin_page(PageId{file_handle_->fd_, rid_.page_no}, false);
                return;
            }
            
            // 当前页面没有记录，继续查找下一页
            file_handle_->buffer_pool_manager_->unpin_page(PageId{file_handle_->fd_, rid_.page_no}, false);
        } catch (...) {
            // 页面不存在，继续查找下一页
        }
        
        rid_.page_no++;
    }
    
    // 3. 所有页面都遍历完了，到达末尾
    rid_.page_no = RM_NO_PAGE;
}

/**
 * @brief ​ 判断是否到达文件末尾
 */
bool RmScan::is_end() const {
    // 判断是否到达文件末尾
    return rid_.page_no == RM_NO_PAGE;
}

/**
 * @brief RmScan内部存放的rid
 */
Rid RmScan::rid() const {
    return rid_;
}
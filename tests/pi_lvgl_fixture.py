"""Minimal synthetic fixture preserving only the pinned CLVGL block shape."""
def wrapper(root):
    p=root/"addon"/"lvgl"/"lvgl.cpp"
    p.parent.mkdir(parents=True,exist_ok=True)
    source="""boolean CLVGL::Initialize (void)
{
\tif (m_pMouseDevice == 0)
\t{
\t\tm_pTouchScreen->RegisterEventHandler (TouchScreenEventHandler);
\t}

\tstatic lv_indev_t *indev = lv_indev_create ();
}
void CLVGL::Update (boolean bPlugAndPlayUpdated)
{
\tif (m_pMouseDevice != 0)
\t{
\t\tm_pMouseDevice->UpdateCursor ();
\t}
\telse if (m_pTouchScreen != 0)
\t{
\t\tm_pTouchScreen->Update ();
\t}
}

void CLVGL::DisplayFlush () {}
void CLVGL::MouseRemovedHandler ()
{
\ts_pThis->m_pMouseDevice = 0;
}
"""
    p.write_text(source)
    return p
